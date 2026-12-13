#include <algorithm>
#include <unordered_set>
#include <optional>
#include <iomanip>
#include <cstddef>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <unordered_map>
#include "volia_unicode.hpp"
#ifdef _WIN32
#include <windows.h>
#endif

#include "volia_ast_json.hpp"
#include "volia_lexer.hpp"
#include "volia_parser.hpp"
#include "volia_semantics.hpp"
#include "volia_ir_native.hpp"
#include "volia_codegen_native.hpp"
#include "volia_indent.hpp"

namespace {

struct ImportExpansionState {
  bool indentation_syntax = false;
  std::set<std::string> active;
  std::unordered_map<std::string, std::size_t> loaded;
  std::vector<std::shared_ptr<void>> parser_arenas;
  std::size_t module_count = 0;
  std::size_t next_module_id = 1;
  std::uintmax_t total_module_bytes = 0;
};

void assign_module_identity(Node* node, std::size_t module_id) {
  if (!node) return;
  node->module_id = module_id;
  for (const auto& field : node->children)
    assign_module_identity(field.second, module_id);
  for (Node* item : node->statements) assign_module_identity(item, module_id);
  for (Node* item : node->elements) assign_module_identity(item, module_id);
}

std::string decode_import_path(const Node* node) {
  const std::string encoded = node_raw(node, "path", "\"\"");
  if (encoded.size() < 2 || encoded.front() != '"' || encoded.back() != '"')
    throw Err("VOLIA_INVALID_IMPORT_PATH", "Некоректний шлях імпорту", node ? node->start : Pos{});
  std::string result;
  for (std::size_t i = 1; i + 1 < encoded.size(); ++i) {
    char value = encoded[i];
    if (value != '\\') {
      result += value;
      continue;
    }
    if (++i + 1 >= encoded.size())
      throw Err("VOLIA_INVALID_IMPORT_PATH", "Некоректне екранування шляху імпорту", node->start);
    value = encoded[i];
    switch (value) {
      case '"': result += '"'; break;
      case '\\': result += '\\'; break;
      case 'n': result += '\n'; break;
      case 'r': result += '\r'; break;
      case 't': result += '\t'; break;
      case 'u': {
        if (i + 4 >= encoded.size())
          throw Err("VOLIA_INVALID_IMPORT_PATH", "Некоректний Unicode у шляху імпорту", node->start);
        unsigned codepoint = 0;
        for (int digit = 0; digit < 4; ++digit) {
          const char hex = encoded[++i];
          codepoint <<= 4;
          if (hex >= '0' && hex <= '9') codepoint |= static_cast<unsigned>(hex - '0');
          else if (hex >= 'a' && hex <= 'f') codepoint |= static_cast<unsigned>(hex - 'a' + 10);
          else if (hex >= 'A' && hex <= 'F') codepoint |= static_cast<unsigned>(hex - 'A' + 10);
          else throw Err("VOLIA_INVALID_IMPORT_PATH", "Некоректний Unicode у шляху імпорту", node->start);
        }
        if (codepoint <= 0x7F) result += static_cast<char>(codepoint);
        else if (codepoint <= 0x7FF) {
          result += static_cast<char>(0xC0 | (codepoint >> 6));
          result += static_cast<char>(0x80 | (codepoint & 0x3F));
        } else {
          result += static_cast<char>(0xE0 | (codepoint >> 12));
          result += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
          result += static_cast<char>(0x80 | (codepoint & 0x3F));
        }
        break;
      }
      default:
        throw Err("VOLIA_INVALID_IMPORT_PATH", "Невідома escape-послідовність у шляху імпорту", node->start);
    }
  }
  if (result.empty() || result.find('\0') != std::string::npos)
    throw Err("VOLIA_INVALID_IMPORT_PATH", "Шлях імпорту порожній або містить нульовий байт", node->start);
  return result;
}

void reject_nested_imports(const Node* node) {
  if (!node) return;
  if (node->type == "Import")
    throw Err("VOLIA_IMPORT_TOP_LEVEL_ONLY",
              "Імпорт модулів дозволений лише на верхньому рівні файлу", node->start);
  for (const auto& field : node->children) reject_nested_imports(field.second);
  for (const Node* item : node->statements) reject_nested_imports(item);
  for (const Node* item : node->elements) reject_nested_imports(item);
}

void expand_imports(Node* program, const std::filesystem::path& source_path,
                   ImportExpansionState& state) {
  if (!program || program->type != "Program")
    throw std::runtime_error("Очікувався кореневий вузол Program під час імпорту");
  std::vector<Node*> expanded;
  for (Node* statement : program->statements) {
    if (!statement || statement->type != "Import") {
      reject_nested_imports(statement);
      expanded.push_back(statement);
      continue;
    }

    const std::string requested = decode_import_path(statement);
    std::filesystem::path target = std::filesystem::u8path(requested);
    if (target.is_relative()) target = source_path.parent_path() / target;

    std::error_code path_error;
    std::filesystem::path absolute = std::filesystem::absolute(target, path_error);
    if (path_error)
      throw Err("VOLIA_IMPORT_PATH_FAILED",
                "Не вдалося визначити шлях модуля: " + requested, statement->start);
    std::filesystem::path canonical =
        std::filesystem::weakly_canonical(absolute, path_error);
    if (path_error) canonical = absolute.lexically_normal();
    const std::string key = canonical.generic_u8string();

    if (state.active.count(key))
      throw Err("VOLIA_CIRCULAR_IMPORT",
                "Виявлено циклічний імпорт модуля: " + requested, statement->start);
    const std::string alias = node_raw(statement, "alias", "");
    auto loaded_module = state.loaded.find(key);
    if (loaded_module != state.loaded.end()) {
      if (!alias.empty()) {
        statement->raw.push_back({"targetModuleId",
                                  std::to_string(loaded_module->second)});
        expanded.push_back(statement);
      }
      continue;
    }
    if (++state.module_count > 256)
      throw Err("VOLIA_IMPORT_LIMIT",
                "Перевищено ліміт у 256 імпортованих модулів", statement->start);

    std::error_code existence_error;
    const bool target_exists = std::filesystem::exists(canonical, existence_error);
    if (existence_error)
      throw Err("VOLIA_IMPORT_PATH_FAILED",
                "Не вдалося перевірити шлях модуля: " + requested, statement->start);
    if (!target_exists)
      throw Err("VOLIA_IMPORT_NOT_FOUND",
                "Модуль не знайдено: " + requested, statement->start);

    std::error_code size_error;
    if (!std::filesystem::is_regular_file(canonical, size_error) || size_error)
      throw Err("VOLIA_IMPORT_NOT_FILE",
                "Шлях імпорту має вказувати на звичайний файл: " + requested, statement->start);
    const auto size = std::filesystem::file_size(canonical, size_error);
    if (!size_error) {
      if (size > 16u * 1024u * 1024u ||
          state.total_module_bytes > 64u * 1024u * 1024u - size)
        throw Err("VOLIA_IMPORT_TOO_LARGE",
                  "Перевищено ліміт розміру імпортованих модулів", statement->start);
      state.total_module_bytes += size;
    }

    std::ifstream module_file(canonical, std::ios::binary);
    if (!module_file)
      throw Err("VOLIA_IMPORT_NOT_FOUND",
                "Не вдалося відкрити модуль: " + requested, statement->start);
    const std::string module_source(
        (std::istreambuf_iterator<char>(module_file)), {});
    if (module_file.bad())
      throw Err("VOLIA_IMPORT_READ_FAILED",
                "Помилка читання модуля: " + requested, statement->start);
    if (size_error) {
      const std::uintmax_t actual_size =
          static_cast<std::uintmax_t>(module_source.size());
      if (actual_size > 16u * 1024u * 1024u ||
          state.total_module_bytes > 64u * 1024u * 1024u - actual_size)
        throw Err("VOLIA_IMPORT_TOO_LARGE",
                  "Перевищено ліміт розміру імпортованих модулів", statement->start);
      state.total_module_bytes += actual_size;
    }

    auto module_tokens = state.indentation_syntax
        ? lex_indent_tokens(module_source)
        : Lexer(module_source).run();
    auto module_parser = std::make_unique<Parser>(
        std::move(module_tokens), state.indentation_syntax);
    Node* module_root = module_parser->run();
    state.parser_arenas.push_back(module_parser->ownership());
    const std::size_t module_id = state.next_module_id++;
    assign_module_identity(module_root, module_id);

    if (!alias.empty()) {
      statement->raw.push_back({"targetModuleId", std::to_string(module_id)});
      expanded.push_back(statement);
    }
    state.active.insert(key);
    expand_imports(module_root, canonical, state);
    state.active.erase(key);
    state.loaded.emplace(key, module_id);
    expanded.insert(expanded.end(), module_root->statements.begin(),
                    module_root->statements.end());
  }
  program->statements = std::move(expanded);
}
}
 // Namespace / Простір імен

int main(int argc, char** argv) {
  std::string file;
  bool ast = false;
  bool tokens_mode = false;
  bool check_mode = false;
  bool ir_mode = false;
  bool cpp_mode = false;
  bool strict_types = false;
  std::string syntax = "braces";
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--ast") ast = true;
    else if (arg == "--tokens") tokens_mode = true;
    else if (arg == "--check") check_mode = true;
    else if (arg == "--ir") ir_mode = true;
    else if (arg == "--cpp") cpp_mode = true;
    else if (arg == "--strict-types") strict_types = true;
    else if (arg.rfind("--syntax=", 0) == 0) syntax = arg.substr(9);
    else file = arg;
  }
  if (syntax != "braces" && syntax != "indent") {
    std::cerr << "Unknown syntax mode / Невідомий режим синтаксису: " << syntax << " (expected / очікується braces|indent)\n";
    return 2;
  }
  if ((!ast && !tokens_mode && !check_mode && !ir_mode && !cpp_mode) || file.empty() ||
      (static_cast<int>(ast) + static_cast<int>(tokens_mode) +
       static_cast<int>(check_mode) + static_cast<int>(ir_mode) +
       static_cast<int>(cpp_mode) > 1)) {
    std::cerr << "Usage / Використання: volia_frontend (--ast|--check|--ir|--cpp|--tokens) <file.volia>\\n";
    return 2;
  }
  std::string output_name = file;
#ifdef _WIN32
  if (!file.empty()) {
    int wlen = MultiByteToWideChar(CP_ACP, 0, file.c_str(), -1, nullptr, 0);
    if (wlen > 0) {
      // The Win32 conversion count includes the trailing NUL. Allocate space / Лічильник перетворення Win32 враховує завершальний нульовий символ. Виділи для нього місце
      // for it during conversion, then remove it before storing the path. / під час перетворення, а потім прибери його перед збереженням шляху.
      std::wstring wide(static_cast<size_t>(wlen), L'\0');
      if (MultiByteToWideChar(CP_ACP, 0, file.c_str(), -1, wide.data(), wlen) > 0) {
        wide.pop_back();
        int ulen = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
        if (ulen > 0) {
          std::string utf8(static_cast<size_t>(ulen), '\0');
          if (WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, utf8.data(), ulen, nullptr, nullptr) > 0) {
            utf8.pop_back();
            output_name = utf8;
          }
        }
      }
    }
  }
#endif
  std::ifstream input(file, std::ios::binary);
  if (!input) {
    std::cerr << "{\"ok\":false,\"error\":{\"code\":\"VOLIA_SOURCE_READ_FAILED\","
    "\"message\":\"Не вдалося відкрити файл / Failed to open source file\"}}\n";
    return 2;
  }
  std::string source((std::istreambuf_iterator<char>(input)), {});
  try {
    auto tokens = syntax == "indent" ? lex_indent_tokens(source) : Lexer(source).run();
    if (tokens_mode) {
      std::cout << "{\"ok\":true,\"version\":\"1.350.0-alpha\",\"result\":[";
      for (size_t i = 0; i < tokens.size(); ++i) {
        if (i) std::cout << ",";
        const auto& token = tokens[i];
        std::cout << "{\"kind\":" << jsonq(token.kind)
        << ",\"value\":" << jsonq(token.text)
        << ",\"line\":" << token.start.line
        << ",\"column\":" << token.start.col
        << ",\"endLine\":" << token.end.line
        << ",\"endColumn\":" << token.end.col << "}";
      }
      std::cout << "]}\n";
      return 0;
    }
    Parser parser(std::move(tokens), syntax == "indent");
    Node* root = parser.run();
    ImportExpansionState import_state;
    import_state.indentation_syntax = syntax == "indent";
    if (check_mode || ir_mode || cpp_mode) {
      std::error_code source_path_error;
      const std::filesystem::path input_path = std::filesystem::u8path(output_name);
      std::filesystem::path source_path =
          std::filesystem::absolute(input_path, source_path_error);
      if (source_path_error) source_path = input_path;
      source_path = source_path.lexically_normal();
      std::error_code canonical_error;
      const std::filesystem::path canonical_source =
          std::filesystem::weakly_canonical(source_path, canonical_error);
      if (!canonical_error) source_path = canonical_source;
      import_state.active.insert(source_path.generic_u8string());
      expand_imports(root, source_path, import_state);
    }
    if (check_mode || ir_mode || ast || cpp_mode) {
      SemanticAnalyzer semantics(strict_types);
      const auto& semantic_model = semantics.analyze(root);
      if (cpp_mode) {
        NativeCodeGenerator generator;
        std::cout << generator.generate_value_ref(root, semantic_model.expression_types);
        return 0;
      }
      if (ir_mode) {
        VoliaIRGenerator generator(semantic_model);
        const VoliaIRProgram ir = generator.generate(root);
        std::cout << "{\"ok\":true,\"languageVersion\":\"1.350.0-alpha\",\"sourceName\":"
                  << jsonq(output_name) << ",\"ir\":" << volia_ir_json(ir) << "}\n";
        return 0;
      }
      if (!ast) {
        std::cout << "{\"ok\":true,\"checked\":true,\"languageVersion\":\"1.350.0-alpha\"}\n";
        return 0;
      }
    }
    std::cout << "{\"ok\":true,\"astFormatVersion\":1,\"languageVersion\":\"1.350.0-alpha\","
    "\"sourceName\":" << jsonq(output_name) << ",\"node\":" << nodejson(root) << "}\n";
    return 0;
  } catch (const Err& error) {
    std::cerr << "{\"ok\":false,\"error\":{\"code\":" << jsonq(error.code)
    << ",\"message\":" << jsonq(error.what())
    << ",\"line\":" << error.p.line
    << ",\"column\":" << error.p.col << "}}\n";
    return 1;
  } catch (const std::exception& error) {
    std::cerr << "frontend error: " << error.what() << "\n";
    return 1;
  }
}
