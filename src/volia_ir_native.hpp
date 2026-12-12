#pragma once

#include "volia_ast_json.hpp"
#include "volia_semantics.hpp"

#include <cstddef>

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct VoliaIRInstruction {
  std::string opcode;
  std::vector<std::string> operands;
  std::string result_type = "nothing";
  Pos start, end;
};

struct VoliaIRProgram {
  std::vector<VoliaIRInstruction> instructions;
};

class VoliaIRGenerator {
  const SemanticAnalyzer::Model& semantics_;
  VoliaIRProgram program_;
  std::vector<std::unordered_map<std::string, std::string>> scopes_;
  std::size_t temporary_ = 0;
  std::size_t label_ = 0;
  std::vector<std::pair<std::string, std::string>> loops_;

  static std::string raw(const Node* node, const std::string& key) {
    if (!node) return {};
    for (const auto& field : node->raw)
      if (field.first == key) return field.second;
    return {};
  }

  static Node* child(Node* node, const std::string& key) {
    if (!node) return nullptr;
    for (const auto& field : node->children)
      if (field.first == key) return field.second;
    return nullptr;
  }

  static std::string decoded(const std::string& value) {
    if (value.size() < 2 || value.front() != '"' || value.back() != '"')
      return value;
    std::string out;
    for (std::size_t i = 1; i + 1 < value.size(); ++i) {
      char c = value[i];
      if (c != '\\' || i + 2 >= value.size()) {
        out += c;
        continue;
      }
      c = value[++i];
      switch (c) {
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case '\\': out += '\\'; break;
        case '"': out += '"'; break;
        case '/': out += '/'; break;
        default: out += c; break;
      }
    }
    return out;
  }

  std::string name(const Node* node, const std::string& key) const {
    return decoded(raw(node, key));
  }

  std::string type(const Node* node) const {
    return semantics_.type_of(node);
  }

  std::string temp() { return "%t" + std::to_string(++temporary_); }
  std::string label(const std::string& prefix) {
    return prefix + "." + std::to_string(++label_);
  }

  void emit(const std::string& opcode, std::vector<std::string> operands,
            const std::string& result_type, const Node* source) {
    VoliaIRInstruction instruction;
    instruction.opcode = opcode;
    instruction.operands = std::move(operands);
    instruction.result_type = result_type;
    if (source) {
      instruction.start = source->start;
      instruction.end = source->end;
    }
    program_.instructions.push_back(std::move(instruction));
  }

  void push_scope() { scopes_.emplace_back(); }
  void pop_scope() { if (!scopes_.empty()) scopes_.pop_back(); }

  std::string lookup(const std::string& variable) const {
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
      auto found = scope->find(variable);
      if (found != scope->end()) return found->second;
    }
    return "@" + variable;
  }

  void bind(const std::string& variable, const std::string& value) {
    if (scopes_.empty()) push_scope();
    scopes_.back()[variable] = value;
  }

  std::string expression(Node* node) {
    if (!node) return "null";
    const std::string kind = node->type;
    const std::string result = temp();
    const std::string result_type = type(node);

    if (kind == "Number") {
      emit("const.number", {result, decoded(raw(node, "raw"))}, result_type, node);
      return result;
    }
    if (kind == "String") {
      emit("const.text", {result, decoded(raw(node, "value"))}, "text", node);
      return result;
    }
    if (kind == "Boolean") {
      emit("const.bool", {result, raw(node, "value") == "true" ? "true" : "false"},
           "bool", node);
      return result;
    }
    if (kind == "Identifier") return lookup(name(node, "name"));

    if (kind == "Member") {
      Node* object = child(node, "object");
      if (!object || object->type != "Identifier")
        throw Err("VOLIA_IR_INVALID_MODULE_MEMBER",
                  "Кваліфікатор елемента модуля має бути ідентифікатором | English: The module member qualifier must be an identifier.",
                  node->start);
      const std::string object_name = name(object, "name");
      if (object_name == "self" ||
          (type(object) != "unknown" && type(object) != "function")) {
        emit("object.field.get",
             {result, lookup(object_name), name(node, "name")},
             result_type, node);
      } else {
        emit("module.get",
             {result, object_name, name(node, "name")},
             result_type, node);
      }
      return result;
    }

    if (kind == "Unary") {
      const std::string operand = expression(child(node, "operand"));
      emit("unary", {result, decoded(raw(node, "operator")), operand},
           result_type, node);
      return result;
    }
    if (kind == "Binary") {
      const std::string op = decoded(raw(node, "operator"));
      if (op == "і" || op == "&&" || op == "або" || op == "||") {
        const std::string left = expression(child(node, "left"));
        const bool is_and = op == "і" || op == "&&";
        const std::string evaluate_right = label("logic.rhs");
        const std::string short_value = label("logic.short");
        const std::string done = label("logic.end");
        emit("branch", is_and
             ? std::vector<std::string>{left, evaluate_right, short_value}
             : std::vector<std::string>{left, short_value, evaluate_right},
             "nothing", node);
        emit("label", {short_value}, "nothing", node);
        emit("const.bool", {result, is_and ? "false" : "true"}, "bool", node);
        emit("jump", {done}, "nothing", node);
        emit("label", {evaluate_right}, "nothing", node);
        const std::string right = expression(child(node, "right"));
        emit("value.copy", {result, right}, "bool", node);
        emit("label", {done}, "nothing", node);
        return result;
      }
      const std::string left = expression(child(node, "left"));
      const std::string right = expression(child(node, "right"));
      static const std::unordered_map<std::string, std::string> operations = {
        {"+", "add"}, {"-", "sub"}, {"*", "mul"}, {"/", "div"},
        {"%", "mod"}, {"**", "pow"}, {"==", "cmp.eq"}, {"!=", "cmp.ne"},
        {"<", "cmp.lt"}, {"<=", "cmp.le"}, {">", "cmp.gt"}, {">=", "cmp.ge"}
      };
      auto operation = operations.find(op);
      if (operation == operations.end())
        throw Err("VOLIA_IR_UNSUPPORTED_OPERATOR",
                  "Оператор не має відповідності в нативному IR:  | English: The operator has no native IR mapping: " + op, node->start);
      emit(operation->second, {result, left, right}, result_type, node);
      return result;
    }
    if (kind == "Call") {
      Node* callee = child(node, "callee");
      if (!callee || (callee->type != "Identifier" && callee->type != "Member"))
        throw Err("VOLIA_IR_INVALID_CALL",
                  "IR підтримує виклик іменованих та експортованих модульних функцій | English: The IR supports calls to named functions and exported module functions.",
                  node->start);
      std::vector<std::string> operands;
      if (callee->type == "Member") {
        Node* object = child(callee, "object");
        if (!object || object->type != "Identifier")
          throw Err("VOLIA_IR_INVALID_MODULE_CALL",
                    "Кваліфікатор модульної функції має бути ідентифікатором | English: The module function qualifier must be an identifier.",
                    callee->start);
        const std::string receiver_name = name(object, "name");
        if (type(object) != "unknown" && type(object) != "function") {
          operands = {result, lookup(receiver_name), name(callee, "name")};
          for (Node* argument : node->elements)
            operands.push_back(expression(argument));
          emit("object.method.call", std::move(operands), result_type, node);
        } else {
          operands = {result, receiver_name, name(callee, "name")};
          for (Node* argument : node->elements)
            operands.push_back(expression(argument));
          emit("module.call", std::move(operands), result_type, node);
        }
      } else if (type(node) != "unknown" && type(node) != "nothing" &&
                 type(node) != "integer" && type(node) != "float" &&
                 type(node) != "number" && type(node) != "text" &&
                 type(node) != "bool" && type(node) != "list" &&
                 type(node) != "dict" && type(node) != "function") {
        emit("object.new", {result, name(callee, "name")},
             result_type, node);
      } else {
        operands = {result, name(callee, "name")};
        for (Node* argument : node->elements)
          operands.push_back(expression(argument));
        emit("call", std::move(operands), result_type, node);
      }
      return result;
    }
    if (kind == "Index") {
      const std::string base = expression(child(node, "value"));
      const std::string index = expression(child(node, "index"));
      emit("index.get", {result, base, index}, result_type, node);
      return result;
    }
    if (kind == "List") {
      emit("list.new", {result}, "list", node);
      for (Node* element : node->elements)
        emit("list.push", {result, expression(element)}, "nothing", element);
      return result;
    }
    if (kind == "Dictionary") {
      emit("dict.new", {result}, "dict", node);
      for (Node* entry : node->elements) {
        const std::string key = expression(child(entry, "key"));
        const std::string value = expression(child(entry, "value"));
        emit("dict.set", {result, key, value}, "nothing", entry);
      }
      return result;
    }
    throw Err("VOLIA_IR_UNSUPPORTED_EXPRESSION",
              "Вираз не підтримується нативним IR:  | English: The expression is not supported by native IR: " + kind, node->start);
  }

  void block(Node* node) {
    if (!node) return;
    push_scope();
    for (Node* statement : node->statements) statement_ir(statement);
    pop_scope();
  }

  void statement_ir(Node* node) {
    if (!node) return;
    const std::string kind = node->type;
    if (kind == "Let") {
      const std::string variable = name(node, "name");
      const std::string value = expression(child(node, "value"));
      const std::string slot = temp();
      emit("var.bind", {slot, variable, value}, type(child(node, "value")), node);
      bind(variable, slot);
      return;
    }
    if (kind == "Assign") {
      Node* target = child(node, "target");
      const std::string op = decoded(raw(node, "operator"));
      if (target && target->type == "Identifier") {
        const std::string variable = name(target, "name");
        const std::string slot = lookup(variable);
        const std::string value = expression(child(node, "value"));
        if (op == "=") emit("var.store", {slot, value}, type(child(node, "value")), node);
        else emit("var.update", {slot, op, value}, type(target), node);
      } else if (target && target->type == "Member") {
        Node* object = child(target, "object");
        if (!object || object->type != "Identifier" ||
            (name(object, "name") != "self" &&
             (type(object) == "unknown" || type(object) == "function")))
          throw Err("VOLIA_IR_INVALID_OBJECT_ASSIGNMENT",
                    "Ціль поля повинна бути екземпляром класу | English: A field assignment target must be a class instance.",
                    target->start);
        const std::string instance = lookup(name(object, "name"));
        const std::string field = name(target, "name");
        const std::string value = expression(child(node, "value"));
        if (op == "=")
          emit("object.field.set", {instance, field, value}, "nothing", node);
        else
          emit("object.field.update",
               {instance, field, op, value}, type(target), node);
      } else if (target && target->type == "Index") {
        // Preserve assignment evaluation order: evaluate the container and
        // index exactly once, then evaluate the right-hand side.
        const std::string container = expression(child(target, "value"));
        const std::string index = expression(child(target, "index"));
        const std::string value = expression(child(node, "value"));
        if (op == "=")
          emit("index.set", {container, index, value}, "nothing", node);
        else
          emit("index.update", {container, index, op, value}, type(target), node);
      } else {
        throw Err("VOLIA_IR_INVALID_ASSIGNMENT", "Некоректна ціль присвоювання | English: Invalid assignment target.", node->start);
      }
      return;
    }
    if (kind == "Print") {
      std::vector<std::string> operands;
      for (Node* argument : node->elements) operands.push_back(expression(argument));
      emit("print", std::move(operands), "nothing", node);
      return;
    }
    if (kind == "ExpressionStatement") {
      expression(child(node, "expression"));
      return;
    }
    if (kind == "Return") {
      Node* value = child(node, "value");
      emit("return", value ? std::vector<std::string>{expression(value)}
                           : std::vector<std::string>{},
           value ? type(value) : "nothing", node);
      return;
    }
    if (kind == "Class") {
      const std::string class_name = name(node, "name");
      emit("class.begin", {class_name}, "nothing", node);
      Node* body = child(node, "body");
      if (body) {
        for (Node* member : body->statements) {
          if (!member) continue;
          if (member->type == "Field") {
            emit("class.field",
                 {class_name, name(member, "name"),
                  decoded(raw(member, "declaredType"))},
                 "nothing", member);
          } else if (member->type == "Function") {
            const std::string method_name = name(member, "name");
            emit("class.method.begin",
                 {class_name, method_name,
                  decoded(raw(member, "declaredReturnType"))},
                 "nothing", member);
            push_scope();
            emit("parameter", {"%arg.self", "self", class_name},
                 class_name, member);
            bind("self", "%arg.self");
            for (Node* parameter : member->elements) {
              const std::string parameter_name = name(parameter, "name");
              const std::string argument = "%arg." + parameter_name;
              emit("parameter",
                   {argument, parameter_name,
                    decoded(raw(parameter, "declaredType"))},
                   decoded(raw(parameter, "declaredType")), parameter);
              bind(parameter_name, argument);
            }
            block(child(member, "body"));
            emit("class.method.end", {class_name, method_name},
                 "nothing", member);
            pop_scope();
          }
        }
      }
      emit("class.end", {class_name}, "nothing", node);
      return;
    }
    if (kind == "Function") {
      const std::string function_name = name(node, "name");
      emit("function.begin", {function_name, decoded(raw(node, "declaredReturnType"))}, "nothing", node);
      push_scope();
      for (Node* parameter : node->elements) {
        const std::string parameter_name = name(parameter, "name");
        const std::string argument = "%arg." + parameter_name;
        emit("parameter", {argument, parameter_name, decoded(raw(parameter, "declaredType"))},
             decoded(raw(parameter, "declaredType")), parameter);
        bind(parameter_name, argument);
      }
      block(child(node, "body"));
      emit("function.end", {function_name}, "nothing", node);
      pop_scope();
      return;
    }
    if (kind == "If") {
      const std::string condition = expression(child(node, "condition"));
      const std::string yes = label("if.then");
      const std::string no = label("if.else");
      const std::string done = label("if.end");
      emit("branch", {condition, yes, no}, "nothing", node);
      emit("label", {yes}, "nothing", node);
      block(child(node, "then"));
      emit("jump", {done}, "nothing", node);
      emit("label", {no}, "nothing", node);
      Node* otherwise = child(node, "otherwise");
      if (otherwise && otherwise->type == "Block") block(otherwise);
      else if (otherwise) statement_ir(otherwise);
      emit("label", {done}, "nothing", node);
      return;
    }
    if (kind == "While") {
      const std::string condition_label = label("while.cond");
      const std::string body_label = label("while.body");
      const std::string done = label("while.end");
      emit("label", {condition_label}, "nothing", node);
      const std::string condition = expression(child(node, "condition"));
      emit("branch", {condition, body_label, done}, "nothing", node);
      emit("label", {body_label}, "nothing", node);
      loops_.push_back({condition_label, done});
      block(child(node, "body"));
      loops_.pop_back();
      emit("jump", {condition_label}, "nothing", node);
      emit("label", {done}, "nothing", node);
      return;
    }
    if (kind == "Break" || kind == "Continue") {
      if (loops_.empty())
        throw Err("VOLIA_IR_LOOP_CONTROL_OUTSIDE_LOOP", "Команда циклу поза циклом | English: A loop-control statement appears outside a loop.", node->start);
      emit("jump", {kind == "Break" ? loops_.back().second : loops_.back().first},
           "nothing", node);
      return;
    }
    if (kind == "Pass") return;
    if (kind == "Import") {
      emit("import",
           {name(node, "path"), name(node, "alias"),
            raw(node, "targetModuleId")},
           "nothing", node);
      return;
    }
    if (kind == "IterableFor") {
      const std::string iterable = expression(child(node, "iterable"));
      const std::string iterator = temp();
      emit("iter.begin", {iterator, iterable}, "iterator", node);
      const std::string condition_label = label("for.cond");
      const std::string body_label = label("for.body");
      const std::string done = label("for.end");
      emit("label", {condition_label}, "nothing", node);
      const std::string has_next = temp();
      emit("iter.has_next", {has_next, iterator}, "bool", node);
      emit("branch", {has_next, body_label, done}, "nothing", node);
      emit("label", {body_label}, "nothing", node);
      push_scope();
      const std::string variable = name(node, "name");
      const std::string item = temp();
      emit("iter.next", {item, iterator}, "unknown", node);
      const std::string slot = temp();
      emit("var.bind", {slot, variable, item}, "unknown", node);
      bind(variable, slot);
      loops_.push_back({condition_label, done});
      block(child(node, "body"));
      loops_.pop_back();
      pop_scope();
      emit("jump", {condition_label}, "nothing", node);
      emit("label", {done}, "nothing", node);
      return;
    }
    if (kind == "TryCatch") {
      const std::string handler = label("catch.handler");
      const std::string done = label("catch.end");
      emit("try.begin", {handler}, "nothing", node);
      block(child(node, "attempt"));
      emit("try.end", {}, "nothing", node);
      emit("jump", {done}, "nothing", node);
      emit("label", {handler}, "nothing", node);
      push_scope();
      const std::string error_name = name(node, "errorName");
      const std::string error_value = temp();
      emit("exception.bind", {error_value, error_name}, "text", node);
      bind(error_name, error_value);
      block(child(node, "handler"));
      pop_scope();
      emit("label", {done}, "nothing", node);
      return;
    }
    if (kind == "Raise") {
      const std::string value = expression(child(node, "value"));
      emit("throw", {value}, "nothing", node);
      return;
    }
    throw Err("VOLIA_IR_UNSUPPORTED_STATEMENT",
              "Оператор не підтримується нативним IR:  | English: The statement is not supported by native IR: " + kind, node->start);
  }

public:
  explicit VoliaIRGenerator(const SemanticAnalyzer::Model& model)
      : semantics_(model) {}

  VoliaIRProgram generate(Node* root) {
    program_.instructions.clear();
    scopes_.clear();
    loops_.clear();
    temporary_ = 0;
    label_ = 0;
    push_scope();
    emit("program.begin", {}, "nothing", root);
    if (root) for (Node* statement : root->statements) statement_ir(statement);
    emit("program.end", {}, "nothing", root);
    pop_scope();
    return program_;
  }
};

inline std::string volia_ir_json(const VoliaIRProgram& program) {
  std::string out = "{\"instructions\":[";
  for (std::size_t i = 0; i < program.instructions.size(); ++i) {
    if (i) out += ",";
    const auto& instruction = program.instructions[i];
    out += "{\"opcode\":" + jsonq(instruction.opcode) +
           ",\"operands\":[";
    for (std::size_t j = 0; j < instruction.operands.size(); ++j) {
      if (j) out += ",";
      out += jsonq(instruction.operands[j]);
    }
    out += "],\"resultType\":" + jsonq(instruction.result_type) +
           ",\"span\":{\"start\":" + posjson(instruction.start) +
           ",\"end\":" + posjson(instruction.end) + "}}";
  }
  return out + "]}";
}
