#include <algorithm>
#include <cmath>
#include <iomanip>
#include <memory>
#include <unordered_map>
#include <variant>
#include <cctype>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <cstdint>
#include <map>
#include <random>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "volia_unicode.hpp"

#include <windows.h>
#include <propidl.h>
#undef CreateWindow
#undef DrawText
#include "volia_gui/volia_window_win32.cpp"
#include "volia_gui/volia_desktop_automation_win32.cpp"
#include "volia_gui/volia_gui_bindings.hpp"
#endif
namespace {
#include "volia_ast_json.hpp"
#include "volia_lexer.hpp"
#include "volia_parser.hpp"
#include "volia_indent.hpp"
#include "volia_runtime.hpp"
}
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <io.h>
#include <fcntl.h>
#endif
int main(int argc, char** argv) {
#ifdef _WIN32
  // Keep \n as plain LF even when stdout is redirected to a file: text-mode CRLF
  // translation makes expected-output diffs fail on Windows for identical content.
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  constexpr std::uintmax_t MAX_SOURCE_BYTES = 16u * 1024u * 1024u;
  std::vector<std::string> args;
#ifdef _WIN32
  // Convert Windows command-line arguments to UTF-8 before parsing.
    int wide_count = 0;
    LPWSTR* wide_args = CommandLineToArgvW(GetCommandLineW(), &wide_count);
    if (wide_args != nullptr) {
      for (int i = 1; i < wide_count; ++i) {
        const int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wide_args[i], -1, nullptr, 0,
          nullptr, nullptr);
        if (utf8_len > 1) {
          std::string arg(static_cast<std::size_t>(utf8_len - 1), '\0');
          WideCharToMultiByte(CP_UTF8, 0, wide_args[i], -1, arg.data(), utf8_len,
            nullptr, nullptr);
          args.push_back(std::move(arg));
        }
      }
      LocalFree(wide_args);
    } else {
      for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
    }
  }
#else
  for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
#endif
  (void)argc;
  (void)argv;
  std::string file;
  std::string syntax = "braces";
  for (const auto& arg : args) {
    if (arg.rfind("--syntax=", 0) == 0) syntax = arg.substr(9);
    else file = arg;
  }
  if ((syntax != "braces" && syntax != "indent") || file.empty()) {
    std::cerr << "Usage: volia_run [--syntax=braces|indent] file.volia\n";
    return 2;
  }
  // std::filesystem::path будуємо з UTF-8-рядка явно через u8path(): так
  // вузьке представлення гарантовано інтерпретується як UTF-8 (на Linux
  // воно теж UTF-8). Без цього байти ANSI-сторінки кодів кидають
  // помилку «Cannot convert character sequence» на конструюванні path.
  std::error_code file_ec;
  const std::filesystem::path source_path = std::filesystem::u8path(file);
  const auto source_size = std::filesystem::file_size(source_path, file_ec);
  if (file_ec) { std::cerr << "VOLIA_SOURCE_READ_FAILED: Не вдалося отримати розмір файлу\n"; return
    2; }
  if (source_size > MAX_SOURCE_BYTES) { std::cerr <<
    "VOLIA_SOURCE_SIZE_LIMIT: Розмір початкового файлу перевищує 16 MiB\n"; return 2; }
  std::ifstream input(source_path, std::ios::binary);
  if (!input) { std::cerr << "VOLIA_SOURCE_READ_FAILED: Не вдалося відкрити файл\n"; return 2; }
  std::string source((std::istreambuf_iterator<char>(input)), {});
  if (input.bad()) { std::cerr << "VOLIA_SOURCE_READ_FAILED: Помилка читання початкового файлу\n";
    return 2; }
  try {
    auto tokens = syntax == "indent" ? lex_indent_tokens(source) : Lexer(source).run();
    Parser parser(std::move(tokens), syntax == "indent");
    Node* ast = parser.run();
    Interpreter interpreter;
    return interpreter.run(ast, file, syntax == "indent");
  } catch (const Err& e) {
    std::cerr << e.code << " (" << e.p.line << ":" << e.p.col << "): " << e.what() << '\n';
    return 1;
  } catch (const RuntimeFault& e) {
    std::cerr << e.code << " (" << e.p.line << ":" << e.p.col << "): " << e.what() << '\n';
    return 1;
  } catch (const std::exception& e) {
    std::cerr << "VOLIA_RUNTIME_ERROR: " << e.what() << '\n';
    return 1;
  }
}
