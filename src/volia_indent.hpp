#pragma once
#include <string>
#include <vector>
#include <sstream>
#include "volia_ast_json.hpp"
#include "volia_lexer.hpp"

// Перетворює відступи на потік токенів для Parser; чотири пробіли — один рівень.
// Переноси всередині дужок або після незавершеного оператора є продовженням.
// Convert indentation into Parser tokens; four spaces form one level.
// Newlines inside delimiters or after unfinished operators are continuations.
inline std::vector<Tok> lex_indent_tokens(const std::string& source) {
  std::vector<Tok> result;
  std::vector<int> indents{0};
  std::istringstream input(source);
  std::string line;
  int line_number = 0;
  int delimiter_depth = 0;
  bool previous_header = false;
  bool previous_continuation = false;
  bool saw_statement = false;

  while (std::getline(input, line)) {
    ++line_number;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    // Skip UTF-8 BOM in the first source line.
    if (line_number == 1 && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }

    std::size_t prefix = 0;
    while (prefix < line.size() && (line[prefix] == ' ' || line[prefix] == '\t')) {
      if (line[prefix] == '\t') {
        throw Err("VOLIA_TAB_CHARACTER",
                  "Для відступів використовуйте пробіли, а не табуляцію. / Use spaces for indentation, not tabs.",
                  Pos{line_number, static_cast<int>(prefix + 1)});
      }
      ++prefix;
    }

    const std::string body = line.substr(prefix);
    if (body.empty() || body.rfind("//", 0) == 0) continue;

    auto tokens = Lexer(body).run();
    std::vector<Tok> line_tokens;
    for (auto token : tokens) {
      if (token.kind == "EOF" || token.kind == "NEWLINE") continue;
      token.start.line = line_number;
      token.end.line = line_number;
      token.start.col = static_cast<int>(prefix) + token.start.col;
      token.end.col = static_cast<int>(prefix) + token.end.col;
      if (token.kind == "OP" && token.text == "@") {
        throw Err("VOLIA_UNKNOWN_CHARACTER", "Невідомий символ у вихідному коді. / Unknown source-code character.", token.start);
      }
      line_tokens.push_back(token);
    }
    if (line_tokens.empty()) continue;

    const bool continuation = delimiter_depth > 0 || previous_continuation;
    const int indentation = static_cast<int>(prefix);
    const std::string& first_token = line_tokens.front().text;

    if (!continuation && indentation > indents.back() && first_token == "інакше") {
      throw Err("VOLIA_ELSE_WITHOUT_IF",
                "`інакше` має бути на одному рівні відступу з відповідним `якщо`. / `інакше` must align with its matching `якщо`.",
                line_tokens.front().start);
    }
    if (!continuation && indentation > indents.back() && first_token == "зловити") {
      throw Err("VOLIA_CATCH_WITHOUT_TRY",
                "`зловити` має бути на одному рівні відступу з відповідним `спробувати`. / `зловити` must align with its matching `спробувати`.",
                line_tokens.front().start);
    }

    if (!continuation) {
      if (indentation % 4 != 0) {
        throw Err("VOLIA_INVALID_INDENT_WIDTH",
                  "Відступ має бути кратним чотирьом пробілам. / Indentation must be a multiple of four spaces.",
                  Pos{line_number, 1});
      }
      if (!saw_statement && indentation != 0) {
        throw Err("VOLIA_UNEXPECTED_INDENT",
                  "Неочікуваний відступ на верхньому рівні програми. / Unexpected indentation at the top level.",
                  Pos{line_number, 1});
      }
      if (previous_header && indentation <= indents.back()) {
        throw Err("VOLIA_EXPECTED_INDENT",
                  "Після заголовка блоку потрібен відступ у чотири пробіли. / A block header must be followed by four spaces of indentation.",
                  Pos{line_number, 1});
      }
      if (!previous_header && indentation > indents.back()) {
        throw Err("VOLIA_UNEXPECTED_INDENT",
                  "Відступ без заголовка блоку. / Indentation without a block header.",
                  Pos{line_number, 1});
      }
      if (indentation > indents.back()) {
        indents.push_back(indentation);
        result.push_back({"INDENT", "", Pos{line_number, 1},
                          Pos{line_number, static_cast<int>(prefix + 1)}, 0, 0});
      } else if (indentation < indents.back()) {
        while (indents.size() > 1 && indentation < indents.back()) {
          indents.pop_back();
          result.push_back({"DEDENT", "", Pos{line_number, 1},
                            Pos{line_number, static_cast<int>(prefix + 1)}, 0, 0});
        }
        if (indentation != indents.back()) {
          throw Err("VOLIA_INVALID_INDENT_WIDTH",
                    "Відступ не відповідає попередньому рівню вкладеності. / Indentation does not match a previous nesting level.",
                    Pos{line_number, 1});
        }
      }
    }

    for (const auto& token : line_tokens) {
      if (token.text == "(" || token.text == "[" || token.text == "{") ++delimiter_depth;
      else if (token.text == ")" || token.text == "]" || token.text == "}") {
        if (delimiter_depth > 0) --delimiter_depth;
      }
    }

    const std::string& first = line_tokens.front().text;
    const std::string& last = line_tokens.back().text;
    if ((first == "якщо" || first == "інакше" || first == "поки" ||
         first == "для" || first == "функція" || first == "спробувати" ||
         first == "зловити") && last == "{") {
      throw Err("VOLIA_BRACE_BLOCK_REMOVED",
                "Фігурні дужки для блоків не використовуються; застосуйте відступи. / Curly braces are not used for blocks; use indentation.",
                line_tokens.back().start);
    }
    if (line_tokens.size() == 1 && last == "}") {
      throw Err("VOLIA_BRACE_BLOCK_REMOVED",
                "Закривальна фігурна дужка не підтримується в синтаксисі з відступами. / A closing brace is not supported in indentation syntax.",
                line_tokens.front().start);
    }
    previous_header = delimiter_depth == 0 &&
      (first == "якщо" || first == "інакше" || first == "поки" ||
       first == "для" || first == "функція" || first == "спробувати" ||
       first == "зловити");

    previous_continuation = delimiter_depth > 0 ||
      last == "+" || last == "-" || last == "*" || last == "/" ||
      last == "%" || last == "**" || last == "=" || last == "+=" ||
      last == "-=" || last == "*=" || last == "/=" || last == "%=" ||
      last == "," || last == "->";

    result.insert(result.end(), line_tokens.begin(), line_tokens.end());
    if (!delimiter_depth && !previous_continuation) {
      result.push_back({"NEWLINE", "", Pos{line_number, static_cast<int>(line.size() + 1)},
                        Pos{line_number, static_cast<int>(line.size() + 1)}, 0, 0});
    }
    if (!continuation) saw_statement = true;
  }

  if (previous_header) {
    throw Err("VOLIA_EXPECTED_INDENT",
              "Після заголовка блоку очікується вкладений блок. / A block header must be followed by an indented block.",
              Pos{line_number + 1, 1});
  }
  if (delimiter_depth > 0) {
    throw Err("VOLIA_UNCLOSED_DELIMITER",
              "Незакрита дужка або інший обмежувач. / Unclosed delimiter.",
              Pos{line_number + 1, 1});
  }
  while (indents.size() > 1) {
    indents.pop_back();
    result.push_back({"DEDENT", "", Pos{line_number + 1, 1},
                      Pos{line_number + 1, 1}, 0, 0});
  }
  result.push_back({"EOF", "", Pos{line_number + 1, 1},
                    Pos{line_number + 1, 1}, 0, 0});
  return result;
}
