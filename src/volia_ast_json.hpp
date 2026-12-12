#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <sstream>

std::string jsonq(const std::string& s) {
  std::ostringstream o;
  o << '"';
  for (unsigned char c : s) {
    switch (c) {
      case '"': o << "\\\""; break;
      case '\\': o << "\\\\"; break;
      case '\n': o << "\\n"; break;
      case '\r': o << "\\r"; break;
      case '\t': o << "\\t"; break;
      default:
        if (c < 0x20) {
          const char* h = "0123456789abcdef";
          o << "\\u00" << h[c >> 4] << h[c & 15];
        } else {
          o << c;
        }
    }
  }
  o << '"';
  return o.str();
}

struct Pos {
  int line = 1, col = 1;
};

struct Tok {
  std::string kind, text;
  Pos start, end;
  size_t a = 0, b = 0;
};

struct Err : std::runtime_error {
  std::string code;
  Pos p;
  Err(std::string c, std::string m, Pos x)
      : std::runtime_error(m), code(std::move(c)), p(x) {}
};

struct RuntimeFault : std::runtime_error {
  std::string code;
  Pos p;
  RuntimeFault(std::string c, std::string m, Pos x)
      : std::runtime_error(std::move(m)), code(std::move(c)), p(x) {}
};

struct Node {
  std::string type;
  Pos start, end;
  // Українська: Внутрішній ідентифікатор модуля; навмисно не входить до серіалізованого AST.
  // English: Internal source-module identity; deliberately excluded from the serialized AST.
  std::size_t module_id = 0;
  std::vector<std::pair<std::string, std::string>> raw;
  std::vector<std::pair<std::string, Node*>> children;
  std::vector<Node*> statements;
  std::vector<Node*> elements;
};

inline std::string posjson(Pos p) {
  return "{\"line\":" + std::to_string(p.line) +
         ",\"column\":" + std::to_string(p.col) + "}";
}

inline std::string node_raw(const Node* node, const std::string& key,
                            const std::string& fallback = "null") {
  if (!node) return fallback;
  for (const auto& field : node->raw)
    if (field.first == key) return field.second;
  return fallback;
}

inline const Node* node_child(const Node* node, const std::string& key) {
  if (!node) return nullptr;
  for (const auto& field : node->children)
    if (field.first == key) return field.second;
  return nullptr;
}

inline std::string nodejson(const Node* node);

inline std::string node_array_json(const std::vector<Node*>& nodes) {
  std::string out = "[";
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    if (i) out += ",";
    out += nodejson(nodes[i]);
  }
  return out + "]";
}

// Українська: Серіалізує внутрішнє представлення парсера у версійний публічний контракт AST.
// Службові поля не копіюються повністю, щоб уникнути дублювання ключів JSON.
// English: Serialize the parser's internal representation into the versioned public AST
// contract. Internal convenience fields are not copied wholesale to avoid duplicate JSON keys.
inline std::string nodejson(const Node* node) {
  if (!node) return "null";

  std::string out = "{\"type\":" + jsonq(node->type) +
      ",\"span\":{\"start\":" + posjson(node->start) +
      ",\"end\":" + posjson(node->end) + "}";

  const auto raw = [&](const std::string& key,
                       const std::string& source,
                       const std::string& fallback = "null") {
    out += "," + jsonq(key) + ":" + node_raw(node, source, fallback);
  };
  const auto child = [&](const std::string& key,
                         const std::string& source,
                         bool nullable = false) {
    const Node* value = node_child(node, source);
    out += "," + jsonq(key) + ":" +
           (value ? nodejson(value) : (nullable ? "null" : "null"));
  };
  const auto array = [&](const std::string& key,
                         const std::vector<Node*>& values) {
    out += "," + jsonq(key) + ":" + node_array_json(values);
  };

  const std::string& kind = node->type;
  if (kind == "Program" || kind == "Block") {
    array("body", node->statements);
  } else if (kind == "Let") {
    raw("name", "name");
    child("value", "value");
    raw("declaredType", "declaredType");
  } else if (kind == "Assign") {
    child("target", "target");
    raw("operator", "operator");
    child("value", "value");
  } else if (kind == "ExpressionStatement") {
    child("expression", "expression");
  } else if (kind == "Print") {
    array("args", node->elements);
  } else if (kind == "Import") {
    raw("path", "path");
  } else if (kind == "Return") {
    child("value", "value", true);
  } else if (kind == "If") {
    child("condition", "condition");
    child("then", "then");
    child("otherwise", "otherwise", true);
  } else if (kind == "While") {
    child("condition", "condition");
    child("body", "body");
  } else if (kind == "IterableFor") {
    raw("name", "name");
    child("iterable", "iterable");
    child("body", "body");
  } else if (kind == "Class") {
    raw("name", "name");
    child("body", "body");
  } else if (kind == "Field") {
    raw("name", "name");
    raw("declaredType", "declaredType");
  } else if (kind == "Function") {
    raw("name", "name");
    array("params", node->elements);
    raw("declaredReturnType", "declaredReturnType");
    child("body", "body");
    raw("exported", "exported", "false");
  } else if (kind == "Parameter") {
    raw("name", "name");
    raw("declaredType", "declaredType");
  } else if (kind == "TryCatch") {
    child("attempt", "attempt");
    raw("errorName", "errorName");
    child("handler", "handler");
  } else if (kind == "Raise") {
    child("value", "value");
  } else if (kind == "Identifier") {
    raw("name", "name");
  } else if (kind == "Member") {
    child("object", "object");
    raw("name", "name");
  } else if (kind == "Number") {
    raw("raw", "raw");
  } else if (kind == "String") {
    raw("value", "value");
    raw("raw", "raw");
  } else if (kind == "Boolean") {
    raw("value", "value", "false");
  } else if (kind == "List") {
    array("items", node->elements);
  } else if (kind == "Dictionary") {
    array("entries", node->elements);
  } else if (kind == "DictionaryEntry") {
    child("key", "key");
    child("value", "value");
  } else if (kind == "Unary") {
    raw("operator", "operator");
    child("operand", "operand");
  } else if (kind == "Binary") {
    raw("operator", "operator");
    child("left", "left");
    child("right", "right");
  } else if (kind == "Call") {
    child("callee", "callee");
    array("args", node->elements);
  } else if (kind == "Index") {
    child("value", "value");
    child("index", "index");
  }
  // Українська: Вузли Break, Continue та Pass не мають додаткових полів.
  // English: Break, Continue, and Pass nodes have no additional fields.

  return out + "}";
}
