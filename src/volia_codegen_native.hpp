#pragma once

#include "volia_ast_json.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <map>
#include <iomanip>
#include <functional>
#include <unordered_set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// Перший нативний генератор C++ безпосередньо обробляє дерево Node парсера. / First native C++ source emitter. It consumes the parser's Node tree directly;
// Він навмисно не розбирає JSON і не викликає застарілий генератор Python. / it deliberately does not parse JSON or invoke the legacy Python generator.
class NativeCodeGenerator {
  using Scope = std::unordered_map<std::string, std::string>;
  std::vector<Scope> scopes_;
  std::unordered_map<std::string, const Node*> functions_;
  std::unordered_map<std::string, const Node*> value_functions_;
  std::unordered_map<std::string, std::size_t> value_module_aliases_;
  std::unordered_map<std::string, std::string> value_global_symbols_;
  std::unordered_set<std::string> value_numeric_globals_;
  std::unordered_set<std::string> value_integer_counters_;
  std::unordered_set<std::string> value_main_locals_;
  const std::unordered_map<const Node*, std::string>* value_expression_types_ = nullptr;
  std::size_t current_value_module_id_ = 0;
  std::size_t unique_ = 0;
  unsigned indent_ = 0;

  static std::string raw(const Node* node, const std::string& key,
                         const std::string& fallback = "null") {
    return node_raw(node, key, fallback);
  }

  static std::string decoded(const Node* node, const std::string& key) {
    std::string value = raw(node, key, "\"\"");
    if (value.size() < 2 || value.front() != '"' || value.back() != '"')
      return value;
    const auto hex_value = [](char ch) -> unsigned {
      if (ch >= '0' && ch <= '9') return static_cast<unsigned>(ch - '0');
      if (ch >= 'a' && ch <= 'f') return static_cast<unsigned>(ch - 'a' + 10);
      if (ch >= 'A' && ch <= 'F') return static_cast<unsigned>(ch - 'A' + 10);
      throw std::runtime_error("Некоректна Unicode escape-послідовність у AST | English: Invalid Unicode escape sequence in the AST.");
    };
    const auto append_utf8 = [](std::string& out, unsigned codepoint) {
      if (codepoint <= 0x7F) out += static_cast<char>(codepoint);
      else if (codepoint <= 0x7FF) {
        out += static_cast<char>(0xC0 | (codepoint >> 6));
        out += static_cast<char>(0x80 | (codepoint & 0x3F));
      } else if (codepoint <= 0xFFFF) {
        out += static_cast<char>(0xE0 | (codepoint >> 12));
        out += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codepoint & 0x3F));
      } else {
        out += static_cast<char>(0xF0 | (codepoint >> 18));
        out += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codepoint & 0x3F));
      }
    };
    std::string out;
    out.reserve(value.size() - 2);
    for (std::size_t i = 1; i + 1 < value.size(); ++i) {
      char ch = value[i];
      if (ch != '\\') {
        out += ch;
        continue;
      }
      if (++i + 1 >= value.size())
        throw std::runtime_error("Незавершена escape-послідовність у AST | English: Unterminated escape sequence in the AST.");
      ch = value[i];
      switch (ch) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'u': {
          if (i + 4 >= value.size())
            throw std::runtime_error("Незавершена Unicode escape-послідовність у AST | English: Unterminated Unicode escape sequence in the AST.");
          unsigned codepoint = 0;
          for (int digit = 0; digit < 4; ++digit)
            codepoint = (codepoint << 4) | hex_value(value[++i]);
          if (codepoint >= 0xD800 && codepoint <= 0xDBFF) {
            if (i + 6 >= value.size() || value[i + 1] != '\\' ||
                value[i + 2] != 'u')
              throw std::runtime_error("Некоректна пара Unicode surrogate в AST | English: Invalid Unicode surrogate pair in the AST.");
            i += 2;
            unsigned low = 0;
            for (int digit = 0; digit < 4; ++digit)
              low = (low << 4) | hex_value(value[++i]);
            if (low < 0xDC00 || low > 0xDFFF)
              throw std::runtime_error("Некоректна пара Unicode surrogate в AST | English: Invalid Unicode surrogate pair in the AST.");
            codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (low - 0xDC00);
          } else if (codepoint >= 0xDC00 && codepoint <= 0xDFFF) {
            throw std::runtime_error("Непарний Unicode low surrogate в AST | English: Unpaired Unicode low surrogate in the AST.");
          }
          append_utf8(out, codepoint);
          break;
        }
        default:
          throw std::runtime_error("Непідтримувана escape-послідовність у AST | English: Unsupported escape sequence in the AST.");
      }
    }
    return out;
  }

  static std::string cpp_name(const std::string& name) {
    static const char* hex = "0123456789abcdef";
    std::string result = "v_";
    for (unsigned char byte : name) {
      result += hex[byte >> 4];
      result += hex[byte & 15];
    }
    return result;
  }

  static std::string value_function_key(std::size_t module_id,
                                         const std::string& name) {
    return std::to_string(module_id) + ":" + name;
  }

  static std::string value_module_alias_key(std::size_t module_id,
                                             const std::string& alias) {
    return std::to_string(module_id) + ":" + alias;
  }

  const Node* resolve_aliased_value_function(const Node* call,
                                             const Node* callee) const {
    const Node* object = child(callee, "object");
    if (!object || object->type != "Identifier")
      throw std::runtime_error("Кваліфікатор модуля має бути псевдонімом імпорту | English: The module qualifier must be an imported alias.");
    const std::string alias = decoded(object, "name");
    auto alias_entry = value_module_aliases_.find(
        value_module_alias_key(call->module_id, alias));
    if (alias_entry == value_module_aliases_.end())
      throw std::runtime_error("Невідомий псевдонім модуля | English: Unknown module alias. «" + alias + "»");
    auto function = value_functions_.find(
        value_function_key(alias_entry->second, decoded(callee, "name")));
    if (function == value_functions_.end() ||
        raw(function->second, "exported", "false") != "true")
      throw std::runtime_error("Функція «" + decoded(callee, "name") +
                               "» відсутня або не експортується з модуля | English: » is missing from the module or is not exported.");
    return function->second;
  }

  static std::string value_global_key(std::size_t module_id,
                                       const std::string& name) {
    return std::to_string(module_id) + ":" + name;
  }
  std::string value_global_symbol(std::size_t module_id,
                                  const std::string& name) const {
    auto found = value_global_symbols_.find(value_global_key(module_id, name));
    return found == value_global_symbols_.end() ? std::string{} : found->second;
  }

  const Node* resolve_value_function(const std::string& name,
                                     std::size_t module_id) const {
    auto local = value_functions_.find(value_function_key(module_id, name));
    if (local != value_functions_.end()) return local->second;
    const Node* exported = nullptr;
    for (const auto& entry : value_functions_) {
      const Node* candidate = entry.second;
      if (decoded(candidate, "name") != name ||
          raw(candidate, "exported", "false") != "true") continue;
      if (exported)
        throw std::runtime_error("Неоднозначний експорт функції «" + name +
                                 "» між модулями | English: » is ambiguous across imported modules.");
      exported = candidate;
    }
    return exported;
  }

  std::string value_function_symbol(const Node* node) const {
    return cpp_name("__volia_module_" + std::to_string(node->module_id) +
                    "_" + decoded(node, "name"));
  }

  std::string resolve(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
      auto found = it->find(name);
      if (found != it->end()) return found->second;
    }
    const std::string global = value_global_symbol(current_value_module_id_, name);
    return global.empty() ? cpp_name(name) : global;
  }

  std::string pad() const { return std::string(indent_ * 4, ' '); }

  bool is_numeric_type(const Node* node) const {
    if (!node || !value_expression_types_) return false;
    const auto it = value_expression_types_->find(node);
    return it != value_expression_types_->end() &&
           (it->second == "integer" || it->second == "float" || it->second == "number");
  }

  bool is_integer_type(const Node* node) const {
    if (!node || !value_expression_types_) return false;
    const auto it = value_expression_types_->find(node);
    return it != value_expression_types_->end() && it->second == "integer";
  }

  bool is_native_integer(const Node* node) const {
    if (!node) return false;
    if (node->type == "Number") return is_integer_type(node);
    if (node->type == "Identifier") {
      const std::string key = value_global_key(node->module_id, decoded(node, "name"));
      return value_integer_counters_.count(key) && is_integer_type(node);
    }
    if (node->type == "Unary") {
      const std::string operation = op(node);
      return (operation == "+" || operation == "-") &&
             is_native_integer(child(node, "operand"));
    }
    if (node->type == "Binary") {
      const std::string operation = op(node);
      if (operation != "+" && operation != "-" && operation != "*") return false;
      return is_native_integer(child(node, "left")) &&
             is_native_integer(child(node, "right"));
    }
    return false;
  }

  std::string native_integer_expression(const Node* node) {
    if (node->type == "Number") {
      std::string literal = decoded(node, "raw");
      literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
      return "static_cast<std::int64_t>(" + literal + ")";
    }
    if (node->type == "Identifier")
      return value_global_symbols_.at(value_global_key(node->module_id, decoded(node, "name")));
    if (node->type == "Unary")
      return "(" + op(node) + native_integer_expression(child(node, "operand")) + ")";
    const std::string operation = op(node);
    return "(" + native_integer_expression(child(node, "left")) + " " + operation +
           " " + native_integer_expression(child(node, "right")) + ")";
  }

  bool is_native_numeric(const Node* node) const {
    if (!node) return false;
    if (node->type == "Number") return true;
    if (node->type == "Identifier") {
      const std::string key = value_global_key(node->module_id, decoded(node, "name"));
      return value_numeric_globals_.count(key) && is_numeric_type(node);
    }
    if (node->type == "Unary") {
      const std::string operation = op(node);
      return (operation == "+" || operation == "-") &&
             is_native_numeric(child(node, "operand"));
    }
    if (node->type == "Binary") {
      const std::string operation = op(node);
      if (operation != "+" && operation != "-" && operation != "*") return false;
      return is_native_numeric(child(node, "left")) &&
             is_native_numeric(child(node, "right"));
    }
    return false;
  }

  std::string native_numeric_expression(const Node* node) {
    if (node->type == "Number") {
      std::string literal = decoded(node, "raw");
      literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
      return "static_cast<double>(" + literal + ")";
    }
    if (node->type == "Identifier") {
      const std::string symbol = value_global_symbols_.at(
          value_global_key(node->module_id, decoded(node, "name")));
      return value_integer_counters_.count(
          value_global_key(node->module_id, decoded(node, "name")))
          ? "static_cast<double>(" + symbol + ")" : symbol;
    }
    if (node->type == "Unary")
      return "(" + op(node) + native_numeric_expression(child(node, "operand")) + ")";
    const std::string operation = op(node);
    const Node* left = child(node, "left");
    const Node* right = child(node, "right");
    if (is_native_integer(left) && is_native_integer(right))
      return "(" + native_integer_expression(left) + " " + operation +
             " " + native_integer_expression(right) + ")";
    return "(" + native_numeric_expression(left) + " " + operation +
           " " + native_numeric_expression(right) + ")";
  }

  bool is_native_boolean(const Node* node) const {
    if (!node || node->type != "Binary") return false;
    const std::string operation = op(node);
    if (operation == "&&" || operation == "||")
      return is_native_boolean(child(node, "left")) &&
             is_native_boolean(child(node, "right"));
    if (operation == "==" || operation == "!=" || operation == "<" ||
        operation == "<=" || operation == ">" || operation == ">=")
      return is_native_numeric(child(node, "left")) &&
             is_native_numeric(child(node, "right"));
    return false;
  }

  std::string native_boolean_expression(const Node* node) {
    const std::string operation = op(node);
    if (operation == "&&" || operation == "||")
      return "(" + native_boolean_expression(child(node, "left")) + " " + operation +
             " " + native_boolean_expression(child(node, "right")) + ")";
    const Node* left = child(node, "left");
    const Node* right = child(node, "right");
    if (is_native_integer(left) && is_native_integer(right))
      return "(" + native_integer_expression(left) + " " + operation +
             " " + native_integer_expression(right) + ")";
    return "(" + native_numeric_expression(left) + " " + operation +
           " " + native_numeric_expression(right) + ")";
  }

  static const Node* child(const Node* node, const std::string& key) {
    return node_child(node, key);
  }

  static std::string op(const Node* node) {
    const std::string value = decoded(node, "operator");
    if (value == "і") return "&&";
    if (value == "або") return "||";
    if (value == "не") return "!";
    return value;
  }

  std::string arguments(const Node* call) {
    std::string result;
    for (std::size_t i = 0; i < call->elements.size(); ++i) {
      if (i) result += ", ";
      result += expression(call->elements[i]);
    }
    return result;
  }

  std::string expression(const Node* node) {
    if (!node) throw std::runtime_error("Відсутній вузол виразу | English: Missing expression node.");
    const std::string& kind = node->type;
    if (kind == "Number") {
      std::string literal = decoded(node, "raw");
      literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
      return "static_cast<double>(" + literal + ")";
    }
    if (kind == "String")
      return "std::string(" + raw(node, "value", "\"\"") + ")";
    if (kind == "Boolean")
      return raw(node, "value", "false") == "true" ? "true" : "false";
    if (kind == "Identifier") return resolve(decoded(node, "name"));
    if (kind == "Unary")
      return "(" + op(node) + expression(child(node, "operand")) + ")";
    if (kind == "Binary") {
      const std::string operation = op(node);
      const std::string left = expression(child(node, "left"));
      const std::string right = expression(child(node, "right"));
      if (operation == "+") return "volia_add(" + left + ", " + right + ")";
      if (operation == "/") return "volia_divide(" + left + ", " + right + ")";
      if (operation == "%") return "volia_modulo(" + left + ", " + right + ")";
      if (operation == "**") return "std::pow(" + left + ", " + right + ")";
      return "(" + left + " " + operation + " " + right + ")";
    }
    if (kind == "Call") {
      const Node* callee = child(node, "callee");
      if (!callee || callee->type != "Identifier")
        throw std::runtime_error("Підтримуються лише виклики функцій за ім'ям | English: Only calls to named functions are supported.");
      const std::string name = decoded(callee, "name");
      const std::string args = arguments(node);
      if (functions_.find(name) != functions_.end())
        return cpp_name(name) + "(" + args + ")";
      static const std::unordered_map<std::string, std::string> builtins = {
        {"довжина", "volia_length"}, {"розмір", "volia_length"},
        {"перший", "volia_first"}, {"останній", "volia_last"},
        {"абсолютне", "volia_abs"}, {"абс", "volia_abs"},
        {"степінь", "volia_power"}, {"корінь", "volia_sqrt"},
        {"текст", "volia_to_text"}, {"число", "volia_to_number"},
        {"число_з", "volia_to_number"}, {"обрізати", "volia_trim"},
        {"відсортувати", "volia_sorted"}, {"обернути_список", "volia_reversed"},
        {"сума", "volia_sum"}, {"середнє", "volia_average"},
        {"округлити", "volia_round"}, {"підлога", "std::floor"},
        {"стеля", "std::ceil"}, {"floor", "std::floor"}, {"ceil", "std::ceil"}
      };
      auto builtin = builtins.find(name);
      if (builtin != builtins.end()) return builtin->second + "(" + args + ")";
      return cpp_name(name) + "(" + args + ")";
    }
    if (kind == "Index")
      return "volia_index(" + expression(child(node, "value")) + ", " +
             expression(child(node, "index")) + ")";
    if (kind == "List") {
      std::string result = "std::vector<VoliaValue>{";
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        if (i) result += ", ";
        result += "VoliaValue(" + expression(node->elements[i]) + ")";
      }
      return result + "}";
    }
    if (kind == "Dictionary") {
      std::string result = "std::map<std::string, VoliaValue>{";
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        const Node* entry = node->elements[i];
        const Node* key = child(entry, "key");
        if (!key || key->type != "String")
          throw std::runtime_error("Ключ словника має бути текстовим літералом | English: A dictionary key must be a text literal.");
        if (i) result += ", ";
        result += "{" + expression(key) + ", VoliaValue(" +
                  expression(child(entry, "value")) + ")}";
      }
      return result + "}";
    }
    throw std::runtime_error("Непідтримуваний вираз:  | English: Unsupported expression: " + kind);
  }

  static std::string cpp_string(const std::string& value) {
    std::string output = "\"";
    for (unsigned char byte : value) {
      switch (byte) {
        case '"': output += "\\\""; break;
        case '\\': output += "\\\\"; break;
        case '\n': output += "\\n"; break;
        case '\r': output += "\\r"; break;
        case '\t': output += "\\t"; break;
        case '\b': output += "\\b"; break;
        case '\f': output += "\\f"; break;
        default:
          if (byte < 0x20 || byte == 0x7F) {
            output += '\\';
            output += static_cast<char>('0' + ((byte >> 6) & 0x03));
            output += static_cast<char>('0' + ((byte >> 3) & 0x07));
            output += static_cast<char>('0' + (byte & 0x07));
          } else {
            output += static_cast<char>(byte);
          }
      }
    }
    output += '"';
    return output;
  }

  // Перетворення виразів і операторів на основі ValueRef для нативного виводу C++. / ValueRef-based expression and statement lowering for native C++ output.
  std::string value_expression(const Node* node) {
    if (!node) throw std::runtime_error("Відсутній вузол виразу | English: Missing expression node.");
    const std::string runtime = "__volia_runtime";
    const std::string& kind = node->type;
    if (kind == "Number") {
      std::string literal = decoded(node, "raw");
      literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
      return runtime + ".number(static_cast<double>(" + literal + "))";
    }
    if (kind == "String")
      return runtime + ".text(" + cpp_string(decoded(node, "value")) + ")";
    if (kind == "Boolean")
      return runtime + ".boolean(" +
             (raw(node, "value", "false") == "true" ? "true" : "false") + ")";
    if (kind == "Null" || kind == "Nothing")
      return runtime + ".null()";
    if (kind == "Identifier") {
      const std::string key = value_global_key(node->module_id, decoded(node, "name"));
      if (value_numeric_globals_.count(key))
        return runtime + ".number(" + value_global_symbols_.at(key) + ")";
      return resolve(decoded(node, "name"));
    }
    if (kind == "Member") {
      const Node* object = child(node, "object");
      if (!object || object->type != "Identifier")
        throw std::runtime_error("Некоректний кваліфікатор змінної модуля | English: Invalid module variable qualifier.");
      auto target = value_module_aliases_.find(value_module_alias_key(
          node->module_id, decoded(object, "name")));
      if (target == value_module_aliases_.end())
        throw std::runtime_error("Невідомий псевдонім модуля | English: Unknown module alias.");
      const std::string symbol = value_global_symbol(target->second, decoded(node, "name"));
      if (symbol.empty()) throw std::runtime_error("Не знайдено експортовану змінну | English: Exported variable was not found.");
      return symbol;
    }
    if (kind == "Unary")
      return runtime + ".unary(" + cpp_string(op(node)) + ", " +
             value_expression(child(node, "operand")) + ")";
    if (kind == "Binary") {
      const std::string operation = op(node);
      if (is_native_numeric(node))
        return runtime + ".number(" + native_numeric_expression(node) + ")";
      if (is_native_boolean(node))
        return runtime + ".boolean(" + native_boolean_expression(node) + ")";
      const std::string left = value_expression(child(node, "left"));
      const std::string right = value_expression(child(node, "right"));
      if (operation == "&&" || operation == "і")
        return runtime + ".logical_and([&]() { return " + left +
               "; }, [&]() { return " + right + "; })";
      if (operation == "||" || operation == "або")
        return runtime + ".logical_or([&]() { return " + left +
               "; }, [&]() { return " + right + "; })";
      const std::size_t id = ++unique_;
      const std::string left_value = "__volia_left_" + std::to_string(id);
      const std::string right_value = "__volia_right_" + std::to_string(id);
      return "([&]() { auto " + left_value + " = " + left +
             "; auto " + right_value + " = " + right +
             "; return " + runtime + ".binary(" + cpp_string(operation) +
             ", " + left_value + ", " + right_value + "); }())";
    }
    if (kind == "Index") {
      const std::size_t id = ++unique_;
      const std::string base = "__volia_index_base_" + std::to_string(id);
      const std::string key = "__volia_index_key_" + std::to_string(id);
      return "([&]() { auto " + base + " = " +
             value_expression(child(node, "value")) + "; auto " + key +
             " = " + value_expression(child(node, "index")) + "; return " +
             runtime + ".index(" + base + ", " + key + "); }())";
    }
    if (kind == "List") {
      std::string result = runtime +
          ".make_list(std::vector<ValueRef>{";
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        if (i) result += ", ";
        result += value_expression(node->elements[i]);
      }
      return result + "})";
    }
    if (kind == "Dictionary") {
      std::string result = runtime +
          ".make_dictionary(std::vector<std::pair<std::string, ValueRef>>{";
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        const Node* entry = node->elements[i];
        const Node* key = child(entry, "key");
        if (!key || key->type != "String")
          throw std::runtime_error("Ключ словника має бути текстовим літералом | English: A dictionary key must be a text literal.");
        if (i) result += ", ";
        result += "{" + cpp_string(decoded(key, "value")) + ", " +
                  value_expression(child(entry, "value")) + "}";
      }
      return result + "})";
    }
    if (kind == "Call") {
      const Node* callee = child(node, "callee");
      if (!callee || (callee->type != "Identifier" && callee->type != "Member"))
        throw std::runtime_error("Підтримуються іменовані та кваліфіковані виклики функцій | English: Named and qualified function calls are supported.");
      const std::string name = decoded(callee, "name");
      const Node* target_function = callee->type == "Member"
          ? resolve_aliased_value_function(node, callee)
          : resolve_value_function(name, node->module_id);
      if (target_function) {
        const std::string target_symbol = value_function_symbol(target_function);
        if (node->elements.empty())
          return target_symbol + "(__volia_runtime)";
        const std::size_t id = ++unique_;
        std::string result = "([&]() { ";
        std::string ordered_args;
        for (std::size_t i = 0; i < node->elements.size(); ++i) {
          const std::string local = "__volia_arg_" + std::to_string(id) +
                                    "_" + std::to_string(i);
          result += "auto " + local + " = " +
                    value_expression(node->elements[i]) + "; ";
          if (i) ordered_args += ", ";
          ordered_args += local;
        }
        return result + "return " + target_symbol +
               "(__volia_runtime, " + ordered_args + "); }())";
      }
      if (name == "підключити" || name == "виконати_файл")
        throw std::runtime_error(
            "Динамічне підключення модуля не підтримується native backend;  | English: Dynamic module loading is not supported by the native backend; "
            "використайте оператор імпорт для статичного підключення файлу | English: use an import statement to include a file statically.");
      if (name == "виконати_команду")
        throw std::runtime_error(
            "Запуск зовнішніх команд не реалізований у self-hosted native backend | English: Launching external commands is not implemented in the self-hosted native backend.");
      std::string args;
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        if (i) args += ", ";
        args += value_expression(node->elements[i]);
      }
      return runtime + ".call_builtin(" + cpp_string(name) +
             ", std::vector<ValueRef>{" + args + "})";
    }
    throw std::runtime_error("Непідтримуваний ValueRef-вираз:  | English: Unsupported ValueRef expression: " + kind);
  }

  std::string statement(const Node* node) {
    if (!node) return {};
    const std::string p = pad();
    const std::string& kind = node->type;
    if (kind == "Let") {
      const std::string name = decoded(node, "name");
      const std::string initializer = expression(child(node, "value"));
      ++unique_;
      const std::string emitted = cpp_name(name) + "__volia_" + std::to_string(unique_);
      scopes_.back()[name] = emitted;
      return p + "auto " + emitted + " = " + initializer + ";\n";
    }
    if (kind == "Print") {
      if (node->elements.empty()) return p + "volia_print();\n";
      std::string result = p + "([&]() {\n";
      ++indent_;
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        if (i) result += pad() + "std::cout << ' ';\n";
        result += pad() + "volia_print_one(" + expression(node->elements[i]) + ");\n";
      }
      result += pad() + "std::cout << '\\n';\n";
      --indent_;
      return result + p + "}());\n";
    }
    if (kind == "ExpressionStatement")
      return p + expression(child(node, "expression")) + ";\n";
    if (kind == "Assign") {
      const Node* target = child(node, "target");
      if (!target || (target->type != "Identifier" && target->type != "Index"))
        throw std::runtime_error("Ліва частина присвоєння має бути змінною або індексом | English: The left-hand side of an assignment must be a variable or index.");
      const std::string rhs = expression(child(node, "value"));
      const std::string operation = decoded(node, "operator");
      if (target->type == "Index") {
        // Обчислюємо індексований контейнер і ключ рівно один раз перед правою частиною. / Evaluate the indexed container and key exactly once, before the RHS.
        // volia_index повертає змінне посилання для змінних списків і словників. / volia_index returns a mutable reference for mutable lists/dictionaries.
        const std::size_t id = ++unique_;
        const std::string base = "volia_internal_assign_base_" + std::to_string(id);
        const std::string index = "volia_internal_assign_index_" + std::to_string(id);
        const std::string slot = "volia_internal_assign_slot_" + std::to_string(id);
        std::string result = p + "([&]() {\n";
        ++indent_;
        result += pad() + "auto&& " + base + " = " +
                  expression(child(target, "value")) + ";\n";
        result += pad() + "auto&& " + index + " = " +
                  expression(child(target, "index")) + ";\n";
        result += pad() + "auto&& " + slot + " = volia_index(" + base +
                  ", " + index + ");\n";
        if (operation == "+=")
          result += pad() + slot + " = volia_add(" + slot + ", " + rhs + ");\n";
        else if (operation == "/=")
          result += pad() + slot + " = volia_divide(" + slot + ", " + rhs + ");\n";
        else if (operation == "%=")
          result += pad() + slot + " = volia_modulo(" + slot + ", " + rhs + ");\n";
        else if (operation == "**=")
          result += pad() + slot + " = std::pow(" + slot + ", " + rhs + ");\n";
        else
          result += pad() + slot + " " + operation + " " + rhs + ";\n";
        --indent_;
        return result + p + "}());\n";
      }
      const std::string lhs = expression(target);
      if (operation == "+=") return p + lhs + " = volia_add(" + lhs + ", " + rhs + ");\n";
      if (operation == "/=") return p + lhs + " = volia_divide(" + lhs + ", " + rhs + ");\n";
      if (operation == "%=") return p + lhs + " = volia_modulo(" + lhs + ", " + rhs + ");\n";
      if (operation == "**=") return p + lhs + " = std::pow(" + lhs + ", " + rhs + ");\n";
      return p + lhs + " " + operation + " " + rhs + ";\n";
    }
    if (kind == "Block") {
      std::string result = p + "{\n";
      scopes_.push_back({});
      ++indent_;
      for (const Node* item : node->statements) result += statement(item);
      --indent_;
      scopes_.pop_back();
      return result + p + "}\n";
    }
    if (kind == "If") {
      std::string result = p + "if (" + expression(child(node, "condition")) + ") " +
                           statement(child(node, "then"));
      const Node* otherwise = child(node, "otherwise");
      if (otherwise) {
        while (!result.empty() && result.back() == '\n') result.pop_back();
        result += " else " + statement(otherwise);
      }
      return result;
    }
    if (kind == "While")
      return p + "while (" + expression(child(node, "condition")) + ") " +
             statement(child(node, "body"));
    if (kind == "IterableFor") {
      const std::string source_name = decoded(node, "name");
      ++unique_;
      const std::string local = cpp_name(source_name) + "__volia_loop_" +
                                std::to_string(unique_);
      std::string result = p + "for (auto " + local + " : volia_snapshot(" +
                           expression(child(node, "iterable")) + ")) ";
      scopes_.push_back({{source_name, local}});
      result += statement(child(node, "body"));
      scopes_.pop_back();
      return result;
    }
    if (kind == "Return") {
      const Node* value = child(node, "value");
      return p + (value ? "return " + expression(value) + ";\n" : "return;\n");
    }
    if (kind == "Break") return p + "break;\n";
    if (kind == "Continue") return p + "continue;\n";
    if (kind == "Raise")
      return p + "throw std::runtime_error(volia_to_text(" +
             expression(child(node, "value")) + "));\n";
    if (kind == "TryCatch") {
      std::string result = p + "try " + statement(child(node, "attempt"));
      while (!result.empty() && result.back() == '\n') result.pop_back();
      const std::string error_name = cpp_name(decoded(node, "errorName"));
      result += " catch (const std::exception& __volia_error) {\n";
      ++indent_;
      result += pad() + "std::string " + error_name + " = __volia_error.what();\n";
      result += statement(child(node, "handler"));
      --indent_;
      return result + p + "}\n";
    }
    if (kind == "Pass") return p + ";\n";
    throw std::runtime_error("Непідтримуваний оператор:  | English: Unsupported statement: " + kind);
  }

  std::string value_statement(const Node* node) {
    if (!node) return {};
    const std::string p = pad();
    const std::string runtime = "__volia_runtime";
    const std::string& kind = node->type;
    if (kind == "Let") {
      const std::string name = decoded(node, "name");
      const std::string initializer = value_expression(child(node, "value"));
      const std::string global_symbol = value_global_symbol(node->module_id, name);
      if (!global_symbol.empty()) {
        const std::string key = value_global_key(node->module_id, name);
        if (value_integer_counters_.count(key))
          return p + global_symbol + " = " +
                 native_integer_expression(child(node, "value")) + ";\n";
        if (value_numeric_globals_.count(key))
          return p + global_symbol + " = " +
                 native_numeric_expression(child(node, "value")) + ";\n";
        return p + global_symbol + " = " + initializer + ";";
      }
      const std::string emitted = cpp_name(name) + "__volia_" + std::to_string(++unique_);
      scopes_.back()[name] = emitted;
      return p + "ValueRef " + emitted + " = " + initializer + ";\n";
    }
    if (kind == "Print") {
      std::string result = p + "([&]() {\n";
      ++indent_;
      for (std::size_t i = 0; i < node->elements.size(); ++i) {
        if (i) result += pad() + "std::cout << ' ';\n";
        const Node* value = node->elements[i];
        if (value->type == "String")
          result += pad() + "std::cout << " +
                    cpp_string(decoded(value, "value")) + ";\n";
        else if (is_native_numeric(value))
          result += pad() + "std::cout << " +
                    native_numeric_expression(value) + ";\n";
        else
          result += pad() + runtime + ".print(" +
                    value_expression(value) + ", std::cout);\n";
      }
      result += pad() + "std::cout << '\\n';\n";
      --indent_;
      return result + p + "}());\n";
    }
    if (kind == "ExpressionStatement")
      return p + value_expression(child(node, "expression")) + ";\n";
    if (kind == "Assign") {
      const Node* target = child(node, "target");
      if (!target) throw std::runtime_error("Відсутня ціль присвоєння | English: Missing assignment target.");
      const std::string operation = decoded(node, "operator");
      const Node* rhs_node = child(node, "value");
      if (target->type == "Identifier") {
        const std::string rhs = value_expression(rhs_node);
        const std::string lhs = value_expression(target);
        const std::string key = value_global_key(target->module_id, decoded(target, "name"));
        if (value_integer_counters_.count(key) && is_native_integer(rhs_node)) {
          const std::string native_lhs = value_global_symbols_.at(key);
          if (operation == "=")
            return p + native_lhs + " = " + native_integer_expression(rhs_node) + ";\n";
          std::string integer_op;
          if (operation == "+=") integer_op = "+";
          else if (operation == "-=") integer_op = "-";
          else if (operation == "*=") integer_op = "*";
          if (!integer_op.empty())
            return p + native_lhs + " = " + native_lhs + " " + integer_op + " " +
                   native_integer_expression(rhs_node) + ";\n";
        }
        if (value_numeric_globals_.count(key) && is_native_numeric(rhs_node)) {
          const std::string native_lhs = value_global_symbols_.at(key);
          if (operation == "=")
            return p + native_lhs + " = " + native_numeric_expression(rhs_node) + ";\n";
          std::string native_op;
          if (operation == "+=") native_op = "+";
          else if (operation == "-=") native_op = "-";
          else if (operation == "*=") native_op = "*";
          if (!native_op.empty())
            return p + native_lhs + " = " + native_lhs + " " + native_op + " " +
                   native_numeric_expression(rhs_node) + ";\n";
        }
        if (operation == "=") return p + lhs + " = " + rhs + ";\n";
        std::string binary;
        if (operation == "+=") binary = "+";
        else if (operation == "-=") binary = "-";
        else if (operation == "*=") binary = "*";
        else if (operation == "/=") binary = "/";
        else if (operation == "%=") binary = "%";
        else if (operation == "**=") binary = "**";
        else throw std::runtime_error("Непідтримуваний оператор присвоєння:  | English: Unsupported assignment operator: " + operation);
        const std::string previous = "__volia_previous_" + std::to_string(++unique_);
        const std::string evaluated_rhs = "__volia_rhs_" + std::to_string(unique_);
        return p + "([&]() { auto " + previous + " = " + lhs +
               "; auto " + evaluated_rhs + " = " + rhs + "; " + lhs +
               " = " + runtime + ".binary(" + cpp_string(binary) + ", " +
               previous + ", " + evaluated_rhs + "); }());\n";
      }
      if (target->type == "Index") {
        const std::size_t id = ++unique_;
        const std::string base = "__volia_base_" + std::to_string(id);
        const std::string key = "__volia_key_" + std::to_string(id);
        const std::string rhs = "__volia_rhs_" + std::to_string(id);
        std::string result = p + "([&]() {\n";
        ++indent_;
        result += pad() + "auto " + base + " = " +
                  value_expression(child(target, "value")) + ";\n";
        result += pad() + "auto " + key + " = " +
                  value_expression(child(target, "index")) + ";\n";
        if (operation == "=") {
          result += pad() + "auto " + rhs + " = " + value_expression(rhs_node) + ";\n";
          result += pad() + runtime + ".set_index(" + base + ", " + key + ", " + rhs + ");\n";
        } else {
          std::string binary;
          if (operation == "+=") binary = "+";
          else if (operation == "-=") binary = "-";
          else if (operation == "*=") binary = "*";
          else if (operation == "/=") binary = "/";
          else if (operation == "%=") binary = "%";
          else if (operation == "**=") binary = "**";
          else throw std::runtime_error("Непідтримуваний оператор присвоєння:  | English: Unsupported assignment operator: " + operation);
          const std::string previous = "__volia_previous_" + std::to_string(id);
          result += pad() + "auto " + previous + " = " +
                    runtime + ".index(" + base + ", " + key + ");\n";
          result += pad() + "auto " + rhs + " = " + value_expression(rhs_node) + ";\n";
          result += pad() + runtime + ".set_index(" + base + ", " + key +
                    ", " + runtime + ".binary(" + cpp_string(binary) + ", " +
                    previous + ", " + rhs + "));\n";
        }
        --indent_;
        return result + p + "}());\n";
      }
      throw std::runtime_error("Ліва частина присвоєння має бути змінною або індексом | English: The left-hand side of an assignment must be a variable or index.");
    }
    if (kind == "Block") {
      std::string result = p + "{\n";
      scopes_.push_back({});
      ++indent_;
      for (const Node* item : node->statements) result += value_statement(item);
      --indent_;
      scopes_.pop_back();
      return result + p + "}\n";
    }
    if (kind == "If") {
      std::string result = p + "if (" + runtime + ".truthy(" +
          value_expression(child(node, "condition")) + ")) " +
          value_statement(child(node, "then"));
      const Node* otherwise = child(node, "otherwise");
      if (otherwise) {
        while (!result.empty() && result.back() == '\n') result.pop_back();
        result += " else " + value_statement(otherwise);
      }
      return result;
    }
    if (kind == "While") {
      const Node* condition = child(node, "condition");
      const std::string test = is_native_boolean(condition)
          ? native_boolean_expression(condition)
          : runtime + ".truthy(" + value_expression(condition) + ")";
      return p + "while (" + test + ") " + value_statement(child(node, "body"));
    }
    if (kind == "IterableFor") {
      const std::size_t id = ++unique_;
      const std::string name = decoded(node, "name");
      const std::string local = cpp_name(name) + "__volia_loop_" +
                                std::to_string(id);
      const std::string snapshot = "__volia_snapshot_" + std::to_string(id);
      const std::string iterations = "__volia_iterations_" + std::to_string(id);
      std::string result = p + "{\n";
      ++indent_;
      result += pad() + "auto " + snapshot + " = " + runtime +
          ".snapshot(" + value_expression(child(node, "iterable")) + ");\n";
      result += pad() + "std::size_t " + iterations + " = 0;\n";
      result += pad() + "for (const auto& " + local + " : *" + snapshot + ") {\n";
      ++indent_;
      result += pad() + "if (++" + iterations +
          " > 100000) throw std::runtime_error(\"Перевищено ліміт ітерацій (100000)\");\n";
      scopes_.push_back({{name, local}});
      result += value_statement(child(node, "body"));
      scopes_.pop_back();
      --indent_;
      result += pad() + "}\n";
      --indent_;
      return result + p + "}\n";
    }
    if (kind == "Return") {
      const Node* value = child(node, "value");
      return p + (value ? "return " + value_expression(value) + ";\n" :
                          "return __volia_runtime.null();\n");
    }
    if (kind == "Break") return p + "break;\n";
    if (kind == "Continue") return p + "continue;\n";
    if (kind == "Raise")
      return p + "([&]() { std::ostringstream __volia_error; " + runtime +
          ".print(" + value_expression(child(node, "value")) +
          ", __volia_error); throw std::runtime_error(__volia_error.str()); }());\n";
    if (kind == "TryCatch") {
      std::string result = p + "try " + value_statement(child(node, "attempt"));
      while (!result.empty() && result.back() == '\n') result.pop_back();
      const std::string error_name = cpp_name(decoded(node, "errorName"));
      result += " catch (const std::exception& __volia_error) {\n";
      ++indent_;
      result += pad() + "ValueRef " + error_name +
          " = __volia_runtime.text(__volia_error.what());\n";
      result += value_statement(child(node, "handler"));
      --indent_;
      return result + p + "}\n";
    }
    if (kind == "Pass") return p + ";\n";
    throw std::runtime_error("Непідтримуваний ValueRef-оператор:  | English: Unsupported ValueRef statement: " + kind);
  }

  std::string value_function(const Node* node) {
    std::string result = "ValueRef " + value_function_symbol(node) +
                         "(volia::native_codegen::Runtime& __volia_runtime";
    std::vector<std::string> parameter_names;
    for (const Node* parameter : node->elements)
      parameter_names.push_back(decoded(parameter, "name"));
    for (const std::string& parameter : parameter_names)
      result += ", ValueRef " + cpp_name(parameter);
    result += ") {\n";
    const std::size_t previous_module_id = current_value_module_id_;
    current_value_module_id_ = node->module_id;
    scopes_.push_back({});
    for (const std::string& parameter : parameter_names)
      scopes_.back()[parameter] = cpp_name(parameter);
    ++indent_;
    const Node* body = child(node, "body");
    if (body && body->type == "Block") {
      for (const Node* item : body->statements)
        result += value_statement(item);
    } else {
      result += value_statement(body);
    }
    result += pad() + "return __volia_runtime.null();\n";
    --indent_;
    result += "}\n";
    scopes_.pop_back();
    current_value_module_id_ = previous_module_id;
    return result;
  }

  void collect_calls(const Node* node, std::vector<std::string>& calls) const {
    if (!node) return;
    if (node->type == "Call") {
      const Node* callee = child(node, "callee");
      if (callee && callee->type == "Identifier")
        calls.push_back(decoded(callee, "name"));
    }
    for (const auto& field : node->children)
      collect_calls(field.second, calls);
    for (const Node* item : node->statements)
      collect_calls(item, calls);
    for (const Node* item : node->elements)
      collect_calls(item, calls);
  }

  void order_function(
      const std::string& name,
      std::unordered_map<std::string, int>& state,
      std::vector<const Node*>& ordered) const {
    const int current = state[name];
    if (current == 2) return;
    if (current == 1)
      throw std::runtime_error(
          "Циклічні та взаємні виклики функцій поки не підтримуються нативним генератором:  | English: Recursive and mutually recursive function calls are not yet supported by the native generator: " +
          name);
    auto found = functions_.find(name);
    if (found == functions_.end()) return;
    state[name] = 1;
    std::vector<std::string> calls;
    collect_calls(child(found->second, "body"), calls);
    for (const std::string& dependency : calls)
      if (functions_.find(dependency) != functions_.end())
        order_function(dependency, state, ordered);
    state[name] = 2;
    ordered.push_back(found->second);
  }

  std::string function(const Node* node) {
    const std::string name = decoded(node, "name");
    std::string result;
    std::vector<std::string> parameter_names;
    result += "template<";
    for (std::size_t i = 0; i < node->elements.size(); ++i) {
      if (i) result += ", ";
      result += "class T" + std::to_string(i);
      parameter_names.push_back(decoded(node->elements[i], "name"));
    }
    if (!node->elements.empty()) result += ">\n";
    else result.clear();
    result += "auto " + cpp_name(name) + "(";
    for (std::size_t i = 0; i < parameter_names.size(); ++i) {
      if (i) result += ", ";
      result += "T" + std::to_string(i) + " " + cpp_name(parameter_names[i]);
    }
    result += ") ";
    scopes_.push_back({});
    for (const std::string& parameter : parameter_names)
      scopes_.back()[parameter] = cpp_name(parameter);
    result += statement(child(node, "body"));
    scopes_.pop_back();
    return result + "\n";
  }

public:
  std::string generate_value_ref(
      const Node* root,
      const std::unordered_map<const Node*, std::string>& expression_types) {
    value_expression_types_ = &expression_types;
    if (!root || root->type != "Program")
      throw std::runtime_error("Очікувався кореневий вузол Program | English: Expected a Program root node.");
    scopes_.clear();
    unique_ = 0;
    indent_ = 0;
    functions_.clear();
    value_functions_.clear();
    value_module_aliases_.clear();
    value_global_symbols_.clear();
    value_numeric_globals_.clear();
    value_integer_counters_.clear();
    value_main_locals_.clear();
    current_value_module_id_ = 0;
    for (const Node* item : root->statements) {
      if (item && item->type == "Function") {
        functions_[decoded(item, "name")] = item;
        value_functions_[value_function_key(item->module_id,
                                            decoded(item, "name"))] = item;
      } else if (item && item->type == "Let") {
        const std::string name = decoded(item, "name");
        value_global_symbols_[value_global_key(item->module_id, name)] =
            "__volia_global_" + std::to_string(item->module_id) + "_" + cpp_name(name);
      } else if (item && item->type == "Import") {
        const std::string alias = decoded(item, "alias");
        const std::string target = raw(item, "targetModuleId", "");
        if (!alias.empty() && !target.empty())
          value_module_aliases_[value_module_alias_key(
              item->module_id, alias)] = static_cast<std::size_t>(std::stoull(target));
      }
    }

    // Залишаємо змінні головного модуля локальними в main, якщо згенерована функція / Keep entry-module variables local to main unless a generated function
    // не посилається на них або вони не експортовані для доступу з модулів. / references them or they are exported for module access.
    std::unordered_set<std::string> function_global_references;
    std::function<void(const Node*)> collect_function_globals =
        [&](const Node* node) {
      if (!node) return;
      if (node->type == "Identifier")
        function_global_references.insert(
            value_global_key(node->module_id, decoded(node, "name")));
      for (const auto& field : node->children)
        collect_function_globals(field.second);
      for (const Node* nested : node->statements)
        collect_function_globals(nested);
      for (const Node* nested : node->elements)
        collect_function_globals(nested);
    };
    for (const Node* item : root->statements) {
      if (item && item->type == "Function")
        collect_function_globals(child(item, "body"));
    }
    for (const Node* item : root->statements) {
      if (!item || item->type != "Let" || item->module_id != root->module_id ||
          raw(item, "exported", "false") == "true")
        continue;
      const std::string key =
          value_global_key(item->module_id, decoded(item, "name"));
      if (!function_global_references.count(key))
        value_main_locals_.insert(key);
    }

    // Обережна спеціалізація: глобальна змінна модуля стає native double лише тоді, / Conservative specialization: a module global is native double only when
    // коли семантичний аналіз підтверджує числовий тип ініціалізатора, кожного читання й запису. / semantic analysis proves its initializer, every read, and every write numeric.
    std::unordered_set<std::string> numeric_candidates;
    // Native numeric lowering currently supports literals, numeric identifiers,
    // unary +/- and binary +, -, *. Calls and other expressions must stay ValueRef.
    // Нативне числове зниження наразі підтримує літерали, числові ідентифікатори,
    // унарні +/- та бінарні +, -, *. Виклики й інші вирази залишаються ValueRef.
    std::function<bool(const Node*)> safe_native_numeric_initializer =
        [&](const Node* expression) -> bool {
      if (!expression) return false;
      if (expression->type == "Number") return true;
      if (expression->type == "Identifier") {
        const std::string key = value_global_key(
            expression->module_id, decoded(expression, "name"));
        return is_numeric_type(expression) && numeric_candidates.count(key);
      }
      if (expression->type == "Unary") {
        const std::string operation = op(expression);
        return (operation == "+" || operation == "-") &&
               safe_native_numeric_initializer(child(expression, "operand"));
      }
      if (expression->type == "Binary") {
        const std::string operation = op(expression);
        return (operation == "+" || operation == "-" || operation == "*") &&
               safe_native_numeric_initializer(child(expression, "left")) &&
               safe_native_numeric_initializer(child(expression, "right"));
      }
      return false;
    };
    for (const Node* item : root->statements) {
      if (!item || item->type != "Let") continue;
      const Node* initializer = child(item, "value");
      const std::string key =
          value_global_key(item->module_id, decoded(item, "name"));
      if (is_numeric_type(initializer) &&
          safe_native_numeric_initializer(initializer))
        numeric_candidates.insert(key);
    }
    std::function<void(const Node*)> validate_numeric = [&](const Node* node) {
      if (!node) return;
      if (node->type == "Identifier") {
        const std::string key = value_global_key(node->module_id, decoded(node, "name"));
        if (numeric_candidates.count(key) && !is_numeric_type(node))
          numeric_candidates.erase(key);
      }
      if (node->type == "Assign") {
        const Node* target = child(node, "target");
        if (target && target->type == "Identifier") {
          const std::string key = value_global_key(target->module_id, decoded(target, "name"));
          const std::string operation = decoded(node, "operator");
          const Node* rhs = child(node, "value");
          if (numeric_candidates.count(key) &&
              (!is_numeric_type(rhs) ||
               (operation != "=" && operation != "+=" && operation != "-=" &&
                operation != "*=")))
            numeric_candidates.erase(key);
        }
      }
      for (const auto& entry : node->children) validate_numeric(entry.second);
      for (const Node* item : node->statements) validate_numeric(item);
      for (const Node* item : node->elements) validate_numeric(item);
    };
    validate_numeric(root);
    value_numeric_globals_ = std::move(numeric_candidates);

    // Спеціалізуємо лише обмежений монотонний цілочисельний лічильник циклу. / Specialize only a tightly bounded, monotonic integer loop counter.
    // Початкове значення, межа й крок мають вкладатися в обережний 32-бітний / The initializer, bound, and step must fit in a conservative 32-bit
    // невід'ємний діапазон. Вкладений лічильник може додатково мати один явний / non-negative range. A nested counter may additionally have one literal
    // скид безпосередньо перед циклом у тілі зовнішнього циклу. / reset immediately before its loop in the enclosing loop body.
    auto integer_literal = [&](const Node* node, std::int64_t& value) {
      if (!node || node->type != "Number" || !is_integer_type(node)) return false;
      std::string literal = decoded(node, "raw");
      literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
      try {
        std::size_t used = 0;
        value = std::stoll(literal, &used, 10);
        return used == literal.size() && value >= 0 && value <= 2147483647LL;
      } catch (...) {
        return false;
      }
    };
    std::unordered_map<std::string, const Node*> integer_initializers;
    for (const Node* item : root->statements) {
      if (item && item->type == "Let") {
        const std::string key = value_global_key(item->module_id, decoded(item, "name"));
        if (value_numeric_globals_.count(key) && is_integer_type(child(item, "value")))
          integer_initializers[key] = child(item, "value");
      }
    }
    // Також обходимо вкладені цикли, але не включаємо локальні змінні функцій / Visit loops nested in other loops as well, but keep function-local
    // до цього проходу спеціалізації глобальних змінних модуля. / variables outside this module-global specialization pass.
    std::vector<std::pair<const Node*, const Node*>> integer_loop_candidates;
    std::function<void(const Node*, const Node*)> collect_integer_loops =
        [&](const Node* node, const Node* parent_loop) {
      if (!node || node->type == "Function") return;
      const Node* enclosing_loop = parent_loop;
      if (node->type == "While") {
        integer_loop_candidates.emplace_back(node, parent_loop);
        enclosing_loop = node;
      }
      for (const auto& field : node->children)
        collect_integer_loops(field.second, enclosing_loop);
      for (const Node* nested : node->statements)
        collect_integer_loops(nested, enclosing_loop);
      for (const Node* nested : node->elements)
        collect_integer_loops(nested, enclosing_loop);
    };
    collect_integer_loops(root, nullptr);

    for (const auto& candidate : integer_loop_candidates) {
      const Node* item = candidate.first;
      const Node* parent_loop = candidate.second;
      const Node* condition = child(item, "condition");
      if (!condition || condition->type != "Binary") continue;
      const std::string comparison = op(condition);
      if (comparison != "<" && comparison != "<=") continue;
      const Node* counter = child(condition, "left");
      const Node* bound_node = child(condition, "right");
      if (!counter || counter->type != "Identifier") continue;
      const std::string name = decoded(counter, "name");
      const std::string key = value_global_key(counter->module_id, name);
      if (!value_numeric_globals_.count(key) || !is_integer_type(counter)) continue;
      auto initial = integer_initializers.find(key);
      std::int64_t declared_initial_value = 0, initial_value = 0, bound_value = 0;
      if (initial == integer_initializers.end() ||
          !integer_literal(initial->second, declared_initial_value) ||
          !integer_literal(bound_node, bound_value)) continue;

      // Вкладений лічильник можна скидати безпосередньо перед циклом на кожній / A nested counter may be reset immediately before its loop on each
      // ітерації зовнішнього циклу (наприклад: i = 1; while i <= limit). / enclosing-loop iteration (for example: i = 1; while i <= limit).
      // Дозволяємо лише цей один додатковий запис; усі інші записи залишаються / Accept exactly that one additional write; all other writes remain
      // причиною відмови від спеціалізації. / disqualifying.
      const Node* reset_assignment = nullptr;
      if (parent_loop) {
        const Node* parent_body = child(parent_loop, "body");
        if (parent_body && parent_body->type == "Block") {
          for (std::size_t index = 1; index < parent_body->statements.size(); ++index) {
            if (parent_body->statements[index] != item) continue;
            const Node* previous = parent_body->statements[index - 1];
            if (!previous || previous->type != "Assign") break;
            const Node* target = child(previous, "target");
            std::int64_t reset_value = 0;
            if (target && target->type == "Identifier" &&
                value_global_key(target->module_id, decoded(target, "name")) == key &&
                integer_literal(child(previous, "value"), reset_value)) {
              reset_assignment = previous;
              initial_value = reset_value;
            }
            break;
          }
        }
      }
      if (!reset_assignment) initial_value = declared_initial_value;
      if (bound_value < initial_value) continue;

      const Node* body = child(item, "body");
      if (!body || body->type != "Block") continue;
      const Node* update = nullptr;
      bool direct_body_only = true;
      for (const Node* statement : body->statements) {
        if (!statement) continue;
        // Вкладені цикли while тут безпечні: рекурсивний підрахунок записів нижче / Nested while-loops are safe here: the recursive write count below
        // відхиляє будь-яку вкладену зміну зовнішнього лічильника. / still rejects any nested modification of this outer counter.
        if (statement->type == "If" || statement->type == "IterableFor" ||
            statement->type == "Break" || statement->type == "Continue")
          direct_body_only = false;
        if (statement->type == "Assign") {
          const Node* target = child(statement, "target");
          if (target && target->type == "Identifier" &&
              value_global_key(target->module_id, decoded(target, "name")) == key) {
            if (update) direct_body_only = false;
            update = statement;
          }
        }
      }
      if (!direct_body_only || !update) continue;
      const std::string update_op = decoded(update, "operator");
      const Node* rhs = child(update, "value");
      std::int64_t step = 0;
      bool valid_step = false;
      if (update_op == "+=") valid_step = integer_literal(rhs, step) && step > 0;
      else if (update_op == "=" && rhs && rhs->type == "Binary" &&
               op(rhs) == "+" && child(rhs, "left") &&
               child(rhs, "left")->type == "Identifier" &&
               value_global_key(child(rhs, "left")->module_id,
                                decoded(child(rhs, "left"), "name")) == key)
        valid_step = integer_literal(child(rhs, "right"), step) && step > 0;
      if (!valid_step || bound_value + step > 2147483647LL) continue;

      std::size_t writes = 0;
      std::function<void(const Node*)> count_writes = [&](const Node* current) {
        if (!current) return;
        if (current->type == "Assign") {
          const Node* target = child(current, "target");
          if (target && target->type == "Identifier" &&
              value_global_key(target->module_id, decoded(target, "name")) == key)
            ++writes;
        }
        for (const auto& field : current->children) count_writes(field.second);
        for (const Node* nested : current->statements) count_writes(nested);
        for (const Node* nested : current->elements) count_writes(nested);
      };
      count_writes(root);
      const std::size_t expected_writes = reset_assignment ? 2 : 1;
      if (writes == expected_writes) {
        value_integer_counters_.insert(key);

        // Також спеціалізуємо акумулятор циклу, якщо весь його діапазон можна / Also specialize a loop accumulator when its complete range can be
        // довести до представлення в int64_t. Умови навмисно суворі: один прямий, / proven to fit int64_t. Keep this deliberately narrow: one direct,
        // монотонний сталий крок у тому самому циклі й жодних інших записів. / monotonic constant update in the same loop and no other writes.
        std::uint64_t iterations = 0;
        const std::uint64_t distance =
            static_cast<std::uint64_t>(bound_value - initial_value);
        if (comparison == "<") {
          if (initial_value < bound_value)
            iterations = (distance + static_cast<std::uint64_t>(step) - 1) /
                         static_cast<std::uint64_t>(step);
        } else {
          iterations = distance / static_cast<std::uint64_t>(step) + 1;
        }

        auto small_integer_constant = [&](const Node* expression,
                                          long double& result,
                                          const auto& self) -> bool {
          if (!expression) return false;
          if (expression->type == "Number") {
            if (!is_integer_type(expression)) return false;
            std::string literal = decoded(expression, "raw");
            literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
            try {
              std::size_t used = 0;
              const long long parsed = std::stoll(literal, &used, 10);
              if (used != literal.size()) return false;
              result = static_cast<long double>(parsed);
              return true;
            } catch (...) {
              return false;
            }
          }
          if (expression->type == "Unary") {
            const std::string unary = op(expression);
            if (unary != "+" && unary != "-") return false;
            if (!self(child(expression, "operand"), result, self)) return false;
            if (unary == "-") result = -result;
            return std::fabs(result) <= 2147483647.0L;
          }
          if (expression->type == "Binary") {
            const std::string binary = op(expression);
            if (binary != "+" && binary != "-" && binary != "*") return false;
            long double left = 0, right = 0;
            if (!self(child(expression, "left"), left, self) ||
                !self(child(expression, "right"), right, self)) return false;
            if (binary == "+") result = left + right;
            else if (binary == "-") result = left - right;
            else result = left * right;
            return std::isfinite(static_cast<double>(result)) &&
                   std::fabs(result) <= 2147483647.0L;
          }
          return false;
        };

        for (const Node* statement : body->statements) {
          if (!statement || statement->type != "Assign") continue;
          const Node* target = child(statement, "target");
          if (!target || target->type != "Identifier") continue;
          const std::string accumulator_key =
              value_global_key(target->module_id, decoded(target, "name"));
          if (accumulator_key == key ||
              !value_numeric_globals_.count(accumulator_key) ||
              !is_integer_type(target)) continue;

          auto accumulator_initial = integer_initializers.find(accumulator_key);
          std::int64_t accumulator_start = 0;
          if (accumulator_initial == integer_initializers.end() ||
              !integer_literal(accumulator_initial->second, accumulator_start))
            continue;

          const std::string accumulator_op = decoded(statement, "operator");
          const Node* accumulator_rhs = child(statement, "value");
          long double delta_value = 0;
          bool valid_accumulator_update = false;
          if ((accumulator_op == "+=" || accumulator_op == "-=") &&
              is_integer_type(accumulator_rhs) &&
              small_integer_constant(accumulator_rhs, delta_value,
                                     small_integer_constant)) {
            if (accumulator_op == "-=") delta_value = -delta_value;
            valid_accumulator_update = true;
          } else if (accumulator_op == "=" && accumulator_rhs &&
                     accumulator_rhs->type == "Binary" &&
                     (op(accumulator_rhs) == "+" || op(accumulator_rhs) == "-") &&
                     is_integer_type(accumulator_rhs)) {
            const Node* left = child(accumulator_rhs, "left");
            const Node* right = child(accumulator_rhs, "right");
            if (left && left->type == "Identifier" &&
                value_global_key(left->module_id, decoded(left, "name")) ==
                    accumulator_key &&
                small_integer_constant(right, delta_value,
                                       small_integer_constant)) {
              if (op(accumulator_rhs) == "-") delta_value = -delta_value;
              valid_accumulator_update = true;
            }
          }
          if (!valid_accumulator_update ||
              std::fabs(delta_value) > 2147483647.0L) continue;

          std::size_t accumulator_writes = 0;
          std::function<void(const Node*)> count_accumulator_writes =
              [&](const Node* current) {
            if (!current) return;
            if (current->type == "Assign") {
              const Node* assigned = child(current, "target");
              if (assigned && assigned->type == "Identifier" &&
                  value_global_key(assigned->module_id,
                                   decoded(assigned, "name")) == accumulator_key)
                ++accumulator_writes;
            }
            for (const auto& field : current->children)
              count_accumulator_writes(field.second);
            for (const Node* nested : current->statements)
              count_accumulator_writes(nested);
            for (const Node* nested : current->elements)
              count_accumulator_writes(nested);
          };
          count_accumulator_writes(root);
          if (accumulator_writes != 1) continue;

          // Акумулятор починається з невід'ємного значення та змінюється на сталу / The accumulator starts non-negative and changes by a fixed
          // знакову величину, тому перевірка кінцевої межі доводить, що кожне / signed delta, so checking the final endpoint proves every
          // проміжне значення також можна представити. / intermediate value is also representable.
          const std::int64_t delta = static_cast<std::int64_t>(delta_value);
          if (delta > 0) {
            const std::uint64_t room =
                static_cast<std::uint64_t>(INT64_MAX - accumulator_start);
            if (iterations > room / static_cast<std::uint64_t>(delta)) continue;
          } else if (delta < 0) {
            const std::uint64_t magnitude =
                static_cast<std::uint64_t>(-(delta + 1)) + 1;
            const std::uint64_t room =
                static_cast<std::uint64_t>(accumulator_start) +
                static_cast<std::uint64_t>(INT64_MAX) + 1;
            if (iterations > room / magnitude) continue;
          }
          value_integer_counters_.insert(accumulator_key);
        }
      }
    }

    std::vector<const Node*> program_functions;
    for (const Node* item : root->statements)
      if (item && item->type == "Function")
        program_functions.push_back(item);

    // Генеруємо точку входу першою, щоб підтримку runtime додавати лише тоді, / Emit the entry point first so runtime support is included only when
    // коли згенеровані оператори справді потребують операцій ValueRef/runtime. / generated statements actually need ValueRef/runtime operations.
    scopes_.assign(1, Scope{});
    indent_ = 1;
    std::string main_body;
    for (const Node* item : root->statements) {
      if (!item || item->type == "Function" || item->type == "Import") continue;
      current_value_module_id_ = item->module_id;
      main_body += value_statement(item);
    }

    bool needs_runtime = !program_functions.empty() ||
                         main_body.find("__volia_runtime.") != std::string::npos;
    for (const auto& global : value_global_symbols_) {
      if (!value_numeric_globals_.count(global.first) &&
          !value_integer_counters_.count(global.first)) {
        needs_runtime = true;
        break;
      }
    }

    std::string output;
    output += "#include <cstdint>\n#include <iostream>\n#include <sstream>\n#include <stdexcept>\n#include <string>\n#include <utility>\n#include <vector>\n";
    if (needs_runtime)
      output += "#include \"volia_codegen_runtime.hpp\"\n";
    for (const auto& global : value_global_symbols_) {
      if (value_main_locals_.count(global.first)) continue;
      if (value_integer_counters_.count(global.first))
        output += "static std::int64_t " + global.second + " = 0;\n";
      else if (value_numeric_globals_.count(global.first))
        output += "static double " + global.second + " = 0.0;\n";
      else
        output += "static ValueRef " + global.second + ";\n";
    }
    output += "\n";
    // Оголошуємо всі функції перед визначенням будь-якої з них. Це дозволяє / Declare every function before defining any of them. This permits
    // виклики функцій, оголошених пізніше, рекурсію та взаємну рекурсію. / forward calls, self-recursion, and mutually recursive functions.
    for (const Node* item : program_functions) {
      output += "ValueRef " + value_function_symbol(item) +
                "(volia::native_codegen::Runtime& __volia_runtime";
      for (const Node* parameter : item->elements)
        output += ", ValueRef " + cpp_name(decoded(parameter, "name"));
      output += ");\n";
    }
    output += "\n";
    for (const Node* item : program_functions) output += value_function(item);
    output += "int main() {\n";
    if (needs_runtime)
      output += "    volia::native_codegen::Runtime __volia_runtime;\n";
    for (const auto& global : value_global_symbols_) {
      if (!value_main_locals_.count(global.first)) continue;
      if (value_integer_counters_.count(global.first))
        output += "    std::int64_t " + global.second + " = 0;\n";
      else if (value_numeric_globals_.count(global.first))
        output += "    double " + global.second + " = 0.0;\n";
      else
        output += "    ValueRef " + global.second + ";\n";
    }
    output += main_body;
    output += "    return 0;\n}\n";
    indent_ = 0;
    return output;
  }

  // Зберігаємо початковий API для викликів без даних семантичної моделі. / Preserve the original API for callers without semantic-model data.
  std::string generate_value_ref(const Node* root) {
    static const std::unordered_map<const Node*, std::string> no_types;
    return generate_value_ref(root, no_types);
  }

  std::string generate(const Node* root) {
    if (!root || root->type != "Program")
      throw std::runtime_error("Очікувався кореневий вузол Program | English: Expected a Program root node.");
    functions_.clear();
    for (const Node* item : root->statements) {
      if (item && item->type == "Function")
        functions_[decoded(item, "name")] = item;
    }

    std::vector<const Node*> ordered_functions;
    std::unordered_map<std::string, int> function_state;
    for (const Node* item : root->statements) {
      if (item && item->type == "Function")
        order_function(decoded(item, "name"), function_state, ordered_functions);
    }

    std::string output;
    for (const Node* item : ordered_functions) output += function(item);
    output += "int main() {\n";
    scopes_.assign(1, Scope{});
    ++indent_;
    for (const Node* item : root->statements) {
      if (item && item->type != "Function") output += statement(item);
    }
    output += pad() + "return 0;\n";
    --indent_;
    output += "}\n";
    return output;
  }
};
