#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <cctype>
#include <algorithm>
#include <sstream>
#include "volia_unicode.hpp"
#include "volia_ast_json.hpp"

inline std::string volia_normalize_identifier_nfc(std::string value) {
  // Використовуємо згенеровані таблиці нормалізації Unicode 15.1.0.
  // Use generated Unicode 15.1.0 normalization tables.
  return volia_unicode::nfc(value);
}

class Lexer {
  std::string source;
  bool indent_mode;
  size_t index;
  int line_;
  int col_;
  void advance_byte() {
    const unsigned char byte = static_cast<unsigned char>(source[index]);
    ++index;
    if ((byte & 0xC0) != 0x80) ++col_;
  }
  // LF, CRLF і CR обробляються як один логічний перенос рядка. / Treat LF, CRLF, and CR as one logical line break.
  void advance_newline() {
    if (source[index] == '\r') {
      ++index;
      if (index < source.size() && source[index] == '\n') ++index;
    } else {
      ++index;
    }
    ++line_;
    col_ = 1;
  }
public:
  // Коментарі не потрапляють у потік токенів парсера, але потрібні
  // редакторам для підсвічування синтаксису (див. volia_tokenize нижче).
  std::vector<Tok> comments;
  explicit Lexer(const std::string& src, bool indent = false)
    : source(src), indent_mode(indent), index(0), line_(1), col_(1) {}
  std::vector<Tok> run();
};

std::vector<Tok> Lexer::run() {
  std::vector<Tok> tokens;
  // Пропускаємо UTF-8 BOM: редактори Windows (Notepad, VS Code) часто зберігають
  // файли з маркером порядку байтів, і він не має вважатися частиною програми.
  if (source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xEF &&
      static_cast<unsigned char>(source[1]) == 0xBB &&
      static_cast<unsigned char>(source[2]) == 0xBF) {
    index = 3;
  }
  while (index < source.size()) {
    if (source[index] == '\n' || source[index] == '\r') {
      const Pos start{line_, col_};
      advance_newline();
      tokens.push_back({"NEWLINE", "", start, Pos{line_, col_}, 0, 0});
      continue;
    }
    if (source[index] == ' ' || source[index] == '\t') {
      advance_byte();
      continue;
    }
    if (source[index] == '/' && index + 1 < source.size() && source[index + 1] == '/') {
      const int sl = line_, sc = col_;
      const size_t start = index;
      while (index < source.size() && source[index] != '\n' && source[index] != '\r') {
        advance_byte();
      }
      comments.push_back({"COMMENT", source.substr(start, index - start), Pos{sl, sc},
                          Pos{line_, col_}, start, index});
      continue;
    }
    if (source[index] == '/' && index + 1 < source.size() && source[index + 1] == '*') {
      const Pos comment_start{line_, col_};
      const size_t comment_begin = index;
      advance_byte();
      advance_byte();
      bool closed = false;
      while (index < source.size()) {
        if (source[index] == '*' && index + 1 < source.size() && source[index + 1] == '/') {
          advance_byte();
          advance_byte();
          closed = true;
          break;
        }
        if (source[index] == '\n' || source[index] == '\r') {
          const Pos start{line_, col_};
          advance_newline();
          tokens.push_back({"NEWLINE", "", start, Pos{line_, col_}, 0, 0});
        } else {
          advance_byte();
        }
      }
      if (!closed) {
        throw Err("VOLIA_UNCLOSED_COMMENT", "Незакритий блоковий коментар. / Unclosed block comment.", comment_start);
      }
      comments.push_back({"COMMENT", source.substr(comment_begin, index - comment_begin),
                          comment_start, Pos{line_, col_}, comment_begin, index});
      continue;
    }
    if (source[index] == '"' || source[index] == 39) {
      int sl = line_, sc = col_;
      size_t start = index;
      char q = source[index];
      advance_byte();
      while (index < source.size() && source[index] != q) {
        if (source[index] == '\\' && index + 1 < source.size() &&
            source[index + 1] != '\n' && source[index + 1] != '\r') {
          // Екранована лапка є частиною рядка, а не його завершенням. / An escaped quote belongs to the string, not its terminator.
          advance_byte();
          advance_byte();
        } else if (source[index] == '\n' || source[index] == '\r') {
          advance_newline();
        } else {
          advance_byte();
        }
      }
      if (index >= source.size()) {
        throw Err("VOLIA_UNCLOSED_STRING", "Незакритий текстовий літерал. / Unclosed string literal.", Pos{sl, sc});
      }
      advance_byte();
      tokens.push_back({"STRING", source.substr(start, index-start), Pos{sl, sc}, Pos{line_,col_}, 0,0});
      continue;
    }
    if (source[index] == ';') {
      throw Err("VOLIA_SEMICOLON_NOT_SUPPORTED",
                "Крапка з комою не підтримується; розділяйте команди переносами рядків. / Semicolons are not supported; separate statements with line breaks.",
                Pos{line_, col_});
    }
    if (source[index] >= '0' && source[index] <= '9') {
      const int sl = line_, sc = col_;
      const size_t start = index;
      const auto is_digit = [](char c) { return c >= '0' && c <= '9'; };
      const auto consume_digit_group = [&]() {
        bool previous_was_digit = false;
        while (index < source.size() &&
               (is_digit(source[index]) || source[index] == '_')) {
          const bool digit = is_digit(source[index]);
          if (source[index] == '_' &&
              (!previous_was_digit || index + 1 >= source.size() ||
               !is_digit(source[index + 1]))) {
            throw Err("VOLIA_INVALID_NUMBER",
                      "Некоректний числовий літерал або розділювач цифр. / Invalid numeric literal or digit separator.",
                      Pos{sl, sc});
          }
          previous_was_digit = digit;
          advance_byte();
        }
      };
      consume_digit_group();
      if (index < source.size() && source[index] == '.') {
        if (index + 1 >= source.size() || !is_digit(source[index + 1])) {
          throw Err("VOLIA_INVALID_NUMBER",
                    "Після десяткової крапки мають бути цифри. / Expected digits after the decimal point.",
                    Pos{sl, sc});
        }
        advance_byte();
        consume_digit_group();
      }
      if (index < source.size() && source[index] == '.') {
        throw Err("VOLIA_INVALID_NUMBER",
                  "Числовий літерал може містити лише одну десяткову крапку. / A numeric literal can contain only one decimal point.",
                  Pos{sl, sc});
      }
      tokens.push_back({"NUMBER", source.substr(start, index-start),
                        Pos{sl,sc}, Pos{line_,col_},0,0});
      continue;
    }
    const uint32_t first_codepoint = volia_unicode::codepoint_at(source, index);
    if (volia_unicode::xid_start(first_codepoint)) {
      int sl = line_, sc = col_;
      size_t start = index;
      while (index < source.size()) {
        const uint32_t codepoint = volia_unicode::codepoint_at(source, index);
        if (volia_unicode::xid_continue(codepoint)) {
          // Споживаємо повну кодову точку UTF-8; стовпець оновлюється один раз.
          // Consume the complete UTF-8 code point; update the column only once.
          const size_t width = (std::min)(
            volia_unicode::width_at(source, index), source.size() - index);
          for (size_t byte = 0; byte < width; ++byte) advance_byte();
        } else break;
      }
      std::string text = volia_normalize_identifier_nfc(source.substr(start, index-start));
      std::vector<std::string> kw = {"нехай","якщо","інакше","поки","для","у","функція","повернути","так","істина","ні","хиба","і","або","не","написати","перервати","продовжити","спробувати","зловити","підняти","імпорт","експорт","пропустити","написати","як","клас","поле"};
      std::string kind = std::find(kw.begin(),kw.end(),text)!=kw.end() ? "KW" : "IDENT";
      tokens.push_back({kind,text,Pos{sl,sc},Pos{line_,col_},0,0});
      continue;
    }
    if (static_cast<unsigned char>(source[index]) >= 0x80) {
      throw Err("VOLIA_UNKNOWN_CHARACTER",
                "Невідомий Unicode-символ поза допустимим ідентифікатором. / Unknown Unicode character outside a valid identifier.",
                Pos{line_, col_});
    }
    static const std::vector<std::string> ops = {"**=","<<",">>","==","!=","<=",">=","+=","-=","*=","/=","%=","**","->","&&","||"};
    bool ok = false;
    for (auto& op : ops) {
      if (index + op.size() <= source.size() && source.compare(index, op.size(), op) == 0) {
        Pos s{line_,col_};
        Pos e{line_,col_+(int)op.size()};
        tokens.push_back({"OP",op,s,e,0,0});
        index += op.size(); col_ += (int)op.size(); ok=true; break;
      }
    }
    if (ok) continue;
    if (std::string("(){}[],:.").find(source[index]) != std::string::npos) {
      Pos s{line_,col_};
      Pos e{line_, col_+1};
      tokens.push_back({"PUNCT",std::string(1,source[index]),s,e,0,0});
      advance_byte(); continue;
    }
    Pos s{line_,col_};
    Pos e{line_,col_+1};
    tokens.push_back({"OP",std::string(1,source[index]),s,e,0,0});
    advance_byte();
  }
  Pos s{line_,col_};
  tokens.push_back({"EOF","",s,s,0,0});
  return tokens;
}


// Токенізатор для підсвічування синтаксису в редакторах.
//
// Повертає компактний рядок "тип:початок:довжина;..." (усі зміщення — байти
// UTF-8, 0-based). Типи: ключове, вбудоване, ідент, число, текст, коментар,
// оператор. Функція не кидає винятків на незакритих конструкціях: коментар
// або рядок просто триває до кінця тексту, щоб редактор міг підсвічувати код
// під час набору.
inline std::string volia_tokenize(const std::string& code) {
    static const std::vector<std::string> keywords = {
        "нехай", "якщо", "інакше", "поки", "для", "у", "функція", "повернути",
        "так", "істина", "ні", "хиба", "і", "або", "не", "написати",
        "перервати", "продовжити", "спробувати", "зловити", "підняти",
        "імпорт", "експорт", "пропустити", "як", "клас", "поле"};
    static const std::vector<std::string> builtins = {
        "довжина", "додати", "додати_в_список", "видалити", "видалити_елемент",
        "очистити", "містить", "містить_ключ", "ключі", "значення", "перший",
        "останній", "обернути_список", "відсортувати", "зріз", "діапазон",
        "розділити", "зєднати", "замінити", "обрізати", "повторити_текст",
        "починається_з", "закінчується_на", "містить_текст", "позиція",
        "верхній_регістр", "нижній_регістр", "текст", "число", "мінімум",
        "максимум", "абсолютне", "степінь", "корінь", "підлога", "стеля",
        "округлити", "випадкове_ціле", "сума", "середнє", "прочитати_файл",
        "записати_файл", "дописати_файл", "файл_існує", "створити_папку",
        "видалити_шлях", "перейменувати_шлях", "копіювати_шлях",
        "перемістити_шлях", "список_папки", "помилка_файлу", "інформація_файлу",
        "виконати_команду", "лексеми"};
    static const std::vector<std::string> operators = {
        "**=", "<<", ">>", "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "%=", "**", "->", "&&", "||"};
    const auto is_digit = [](unsigned char c) { return c >= '0' && c <= '9'; };
    const auto is_letter = [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    };
    const auto is_space = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
               c == '\v' || c == '\f';
    };
    std::ostringstream out;
    bool first = true;
    const auto emit = [&](const char* kind, std::size_t start, std::size_t length) {
        if (length == 0) return;
        if (!first) out << ';';
        first = false;
        out << kind << ':' << start << ':' << length;
    };
    const std::size_t n = code.size();
    std::size_t i = 0;
    if (n >= 3 && static_cast<unsigned char>(code[0]) == 0xEF &&
        static_cast<unsigned char>(code[1]) == 0xBB &&
        static_cast<unsigned char>(code[2]) == 0xBF) {
        i = 3;
    }
    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(code[i]);
        if (is_space(c)) { ++i; continue; }
        if (c == '/' && i + 1 < n && code[i + 1] == '/') {
            std::size_t j = i;
            while (j < n && code[j] != 0x0A) ++j;
            emit("коментар", i, j - i);
            i = j;
            continue;
        }
        if (c == '/' && i + 1 < n && code[i + 1] == '*') {
            std::size_t j = i + 2;
            while (j + 1 < n && !(code[j] == '*' && code[j + 1] == '/')) ++j;
            j = (j + 1 < n) ? j + 2 : n;
            emit("коментар", i, j - i);
            i = j;
            continue;
        }
        if (c == '"' || c == 39) {
            const unsigned char quote = c;
            std::size_t j = i + 1;
            while (j < n) {
                if (code[j] == 0x5C && j + 1 < n && code[j + 1] != 0x0A) {
                    j += 2; continue;
                }
                if (static_cast<unsigned char>(code[j]) == quote) { ++j; break; }
                ++j;
            }
            emit("текст", i, j - i);
            i = j;
            continue;
        }
        if (is_digit(c)) {
            std::size_t j = i;
            while (j < n && (is_digit(static_cast<unsigned char>(code[j])) ||
                             code[j] == '_' || code[j] == '.')) ++j;
            emit("число", i, j - i);
            i = j;
            continue;
        }
        if (c > 127 || is_letter(c) || c == '_') {
            std::size_t j = i;
            while (j < n) {
                const unsigned char d = static_cast<unsigned char>(code[j]);
                if (d > 127 || is_letter(d) || is_digit(d) || d == '_' || d == '.') ++j;
                else break;
            }
            const std::string word = code.substr(i, j - i);
            bool keyword = false;
            for (const auto& k : keywords) { if (k == word) { keyword = true; break; } }
            std::string kind = keyword ? "ключове" : "ідент";
            if (!keyword) {
                for (const auto& b : builtins) {
                    if (b == word) { kind = "вбудоване"; break; }
                }
            }
            emit(kind.c_str(), i, j - i);
            i = j;
            continue;
        }
        bool matched = false;
        for (const auto& op : operators) {
            if (i + op.size() <= n && code.compare(i, op.size(), op) == 0) {
                emit("оператор", i, op.size());
                i += op.size();
                matched = true;
                break;
            }
        }
        if (matched) continue;
        emit("оператор", i, 1);
        ++i;
    }
    return out.str();
}
