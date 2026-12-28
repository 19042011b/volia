#pragma once

#include "volia_ast_json.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// Нативний семантичний аналіз AST для фронтенда C++. / Native semantic analysis for the C++ frontend AST.
// Модель зберігається окремо від дерева синтаксису, щоб парсер відповідав лише за синтаксис. / The model is kept separately from the syntax tree so parsing remains syntax-only.
class SemanticAnalyzer {
public:
  struct Model {
    std::unordered_map<const Node*, std::string> expression_types;
    std::string type_of(const Node* node) const {
      auto it = expression_types.find(node);
      return it == expression_types.end() ? "unknown" : it->second;
    }
  };

private:
  struct FunctionSignature {
    std::vector<std::string> parameters;
    std::string result;
    std::size_t module_id = 0;
    bool exported = false;
  };
  struct BuiltinSignature {
    std::size_t minimum_arguments;
    std::size_t maximum_arguments;
    std::vector<std::string> parameter_types;
    std::string result;
  };
  using Scope = std::unordered_map<std::string, std::string>;

  static const std::unordered_map<std::string, BuiltinSignature>& builtins() {
    static const std::unordered_map<std::string, BuiltinSignature> table = {
      {"u32", {1, 1, {""}, "u32"}},
      {"uint32", {1, 1, {""}, "u32"}},
      {"u32_обертати_праворуч", {2, 2, {"u32", "u32"}, "u32"}},
      {"u32_обертати_ліворуч", {2, 2, {"u32", "u32"}, "u32"}},
      {"байтовий_буфер", {0, 0, {}, "byte_buffer"}},
      {"буфер_додати_байт", {2, 2, {"byte_buffer", "u32"}, "byte_buffer"}},
      {"буфер_додати_текст", {2, 2, {"byte_buffer", "text"}, "byte_buffer"}},
      {"буфер_зчитати", {2, 2, {"byte_buffer", "number"}, "u32"}},
      {"буфер_записати", {3, 3, {"byte_buffer", "number", "u32"}, "byte_buffer"}},
      {"буфер_розмір", {1, 1, {"byte_buffer"}, "number"}},
      {"буфер_зчитати_текст", {3, 3, {"byte_buffer", "number", "number"}, "text"}},
      {"utf8_байти", {1, 1, {"text"}, "list"}},
      {"текст_з_utf8_байтів", {1, 1, {"list"}, "text"}},
      {"байти_з_u32", {1, 1, {"u32"}, "list"}},
      {"u32_з_байтів", {1, 1, {"list"}, "u32"}},
      {"байт_додати", {2, 2, {"list", "u32"}, "list"}},
      {"байт_зчитати", {2, 2, {"list", "number"}, "u32"}},
      {"байт_записати", {3, 3, {"list", "number", "u32"}, "list"}},
      {"довжина", {1, 1, {""}, "number"}},
      {"розмір", {1, 1, {""}, "number"}},
      {"length", {1, 1, {""}, "number"}},
      {"len", {1, 1, {""}, "number"}},
      {"додати_до_списку", {2, 2, {"list", ""}, "list"}},
      {"вставити_за_індексом", {3, 3, {"list", "number", ""}, "list"}},
      {"додати", {2, 2, {"list", ""}, "list"}},
      {"видалити_останній", {1, 1, {"list"}, "unknown"}},
      {"видалити_за_індексом", {2, 2, {"list", "number"}, "unknown"}},
      {"видалити_ключ", {2, 2, {"dict", "text"}, "unknown"}},
      {"очистити", {1, 1, {""}, "unknown"}},
      {"містить", {2, 2, {"", ""}, "bool"}},
      {"містить_ключ", {2, 2, {"dict", "text"}, "bool"}},
      {"елемент_або", {3, 3, {"list", "number", ""}, "unknown"}},
      {"значення_або", {3, 3, {"dict", "text", ""}, "unknown"}},
      {"ключі", {1, 1, {"dict"}, "list"}},
      {"значення", {1, 1, {"dict"}, "list"}},
      {"перший", {1, 1, {""}, "unknown"}},
      {"останній", {1, 1, {""}, "unknown"}},
      {"перший_або", {2, 2, {"list", ""}, "unknown"}},
      {"останній_або", {2, 2, {"list", ""}, "unknown"}},
      {"обернути_список", {1, 1, {"list"}, "list"}},
      {"відсортувати", {1, 1, {"list"}, "list"}},
      {"зріз", {3, 3, {"list", "number", "number"}, "list"}},
      {"діапазон", {1, 3, {"number", "number", "number"}, "list"}},
      {"range", {1, 3, {"number", "number", "number"}, "list"}},
      {"розділити", {2, 2, {"text", "text"}, "list"}},
      {"склеїти_текст", {2, 2, {"text", "list"}, "text"}},
      {"мінімум", {1, 1000000000u, {"number"}, "number"}},
      {"максимум", {1, 1000000000u, {"number"}, "number"}},
      {"min", {1, 1000000000u, {"number"}, "number"}},
      {"max", {1, 1000000000u, {"number"}, "number"}},
      {"абсолютне", {1, 1, {"number"}, "number"}},
      {"абс", {1, 1, {"number"}, "number"}},
      {"abs", {1, 1, {"number"}, "number"}},
      {"степінь", {2, 2, {"number", "number"}, "number"}},
      {"pow", {2, 2, {"number", "number"}, "number"}},
      {"підлога", {1, 1, {"number"}, "number"}},
      {"floor", {1, 1, {"number"}, "number"}},
      {"стеля", {1, 1, {"number"}, "number"}},
      {"ceil", {1, 1, {"number"}, "number"}},
      {"корінь", {1, 1, {"number"}, "number"}},
      {"sqrt", {1, 1, {"number"}, "number"}},
      {"округлити", {1, 1, {"number"}, "number"}},
      {"round", {1, 1, {"number"}, "number"}},
      {"ціла_частина", {1, 1, {"number"}, "number"}},
      {"знак_числа", {1, 1, {"number"}, "number"}},
      {"син", {1, 1, {"number"}, "number"}},
      {"sin", {1, 1, {"number"}, "number"}},
      {"кос", {1, 1, {"number"}, "number"}},
      {"cos", {1, 1, {"number"}, "number"}},
      {"тан", {1, 1, {"number"}, "number"}},
      {"tan", {1, 1, {"number"}, "number"}},
      {"лог", {1, 1, {"number"}, "number"}},
      {"log", {1, 1, {"number"}, "number"}},
      {"експонента", {1, 1, {"number"}, "number"}},
      {"exp", {1, 1, {"number"}, "number"}},
      {"обмежити", {3, 3, {"number", "number", "number"}, "number"}},
      {"випадкове_ціле", {2, 2, {"number", "number"}, "number"}},
      {"сума", {1, 1, {"list"}, "number"}},
      {"середнє", {1, 1, {"list"}, "number"}},
      {"текст", {1, 1, {""}, "text"}},
      {"str", {1, 1, {""}, "text"}},
      {"число", {1, 1, {""}, "number"}},
      {"число_з", {1, 1, {""}, "number"}},
      {"обрізати", {1, 1, {"text"}, "text"}},
      {"повторити_текст", {2, 2, {"text", "number"}, "text"}},
      {"починається_з", {2, 2, {"text", "text"}, "bool"}},
      {"закінчується_на", {2, 2, {"text", "text"}, "bool"}},
      {"містить_текст", {2, 2, {"text", "text"}, "bool"}},
      {"позиція", {2, 2, {"text", "text"}, "number"}},
      {"замінити", {3, 3, {"text", "text", "text"}, "text"}},
      {"замінити_текст", {3, 3, {"text", "text", "text"}, "text"}},
      {"тип", {1, 1, {""}, "text"}},
      {"верхній_регістр", {1, 1, {""}, "text"}},
      {"нижній_регістр", {1, 1, {""}, "text"}},
      {"логічне", {1, 1, {""}, "bool"}},
      {"перевірити", {1, 2, {"", ""}, "bool"}},
      {"друк", {0, 1000000000u, {}, "unknown"}},
      {"порожньо", {0, 0, {}, "unknown"}},
      {"null", {0, 0, {}, "unknown"}},
      {"прочитати_файл", {1, 1, {"text"}, "text"}},
      {"записати_файл", {2, 2, {"text", ""}, "bool"}},
      {"дописати_файл", {2, 2, {"text", ""}, "bool"}},
      {"файл_існує", {1, 1, {"text"}, "bool"}},
      {"створити_папку", {1, 1, {"text"}, "bool"}},
      {"видалити", {1, 1, {"text"}, "bool"}},
      {"перейменувати", {2, 2, {"text", "text"}, "bool"}},
      {"копіювати", {2, 2, {"text", "text"}, "bool"}},
      {"перемістити", {2, 2, {"text", "text"}, "bool"}},
      {"список_папки", {1, 1, {"text"}, "list"}},
      {"помилка_файлу", {0, 0, {}, "text"}},
      {"інформація_файлу", {1, 1, {"text"}, "list"}},
      {"лексеми", {1, 1, {"text"}, "text"}}
    };
    return table;
  }

  std::vector<Scope> scopes_;
  std::unordered_map<std::string, std::vector<FunctionSignature>> functions_;
  std::unordered_map<std::string, std::size_t> module_aliases_;
  std::unordered_map<std::string, std::string> exported_module_variables_;
  std::unordered_map<std::string, std::string> module_variables_;
  std::unordered_set<std::string> class_names_;
  std::unordered_map<std::string, std::unordered_map<std::string, std::string>> class_fields_;
  std::unordered_map<std::string, std::unordered_map<std::string, FunctionSignature>> class_methods_;
  std::string active_class_name_;
  Model model_;
  bool strict_types_ = false;
  std::string expected_return_ = "unknown";
  unsigned function_depth_ = 0;
  unsigned loop_depth_ = 0;
  unsigned block_depth_ = 0;
  std::size_t current_module_id_ = 0;

  static std::string module_alias_key(std::size_t module_id,
                                      const std::string& alias) {
    return std::to_string(module_id) + ":" + alias;
  }

  static std::string module_variable_key(std::size_t module_id,
                                          const std::string& name) {
    return std::to_string(module_id) + ":" + name;
  }

  std::string resolve_qualified_variable(const std::string& name,
                                         std::size_t target_module_id) const {
    auto found = exported_module_variables_.find(
        module_variable_key(target_module_id, name));
    return found == exported_module_variables_.end() ? std::string{} : found->second;
  }

  const FunctionSignature* resolve_qualified_function(
      const std::string& name, std::size_t target_module_id) const {
    auto found = functions_.find(name);
    if (found == functions_.end()) return nullptr;
    for (const FunctionSignature& candidate : found->second)
      if (candidate.module_id == target_module_id && candidate.exported)
        return &candidate;
    return nullptr;
  }

  void collect_module_aliases(Node* root) {
    if (!root) return;
    for (Node* node : root->statements) {
      if (!node || node->type != "Import") continue;
      const std::string alias = text(node, "alias");
      const std::string target = raw_field(node, "targetModuleId");
      if (alias.empty() || target.empty()) continue;
      std::size_t target_id = 0;
      try {
        target_id = static_cast<std::size_t>(std::stoull(target));
      } catch (...) {
        fail(node, "VOLIA_INVALID_MODULE_ALIAS",
             "Некоректний ідентифікатор модуля для псевдоніма «" + alias + "»");
      }
      const std::string key = module_alias_key(node->module_id, alias);
      if (!module_aliases_.emplace(key, target_id).second)
        fail(node, "VOLIA_DUPLICATE_MODULE_ALIAS",
             "Псевдонім модуля «" + alias + "» оголошено повторно");
    }
  }

  const FunctionSignature* resolve_function(const std::string& name,
                                             bool& private_match,
                                             bool& ambiguous) const {
    private_match = false;
    ambiguous = false;
    auto found = functions_.find(name);
    if (found == functions_.end()) return nullptr;
    const FunctionSignature* exported_match = nullptr;
    for (const FunctionSignature& candidate : found->second) {
      if (candidate.module_id == current_module_id_) return &candidate;
      if (candidate.exported) {
        if (exported_match) ambiguous = true;
        else exported_match = &candidate;
      } else {
        private_match = true;
      }
    }
    return exported_match;
  }

  static std::string raw_field(const Node* node, const std::string& key) {
    if (!node) return {};
    for (const auto& field : node->raw)
      if (field.first == key) return field.second;
    return {};
  }

  static Node* child(const Node* node, const std::string& key) {
    if (!node) return nullptr;
    for (const auto& field : node->children)
      if (field.first == key) return field.second;
    return nullptr;
  }

  static std::string decode_json_string(const std::string& value) {
    if (value.size() < 2 || value.front() != '"' || value.back() != '"')
      return value;
    std::string out;
    out.reserve(value.size() - 2);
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
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        default: out += c; break;
      }
    }
    return out;
  }

  static std::string text(const Node* node, const std::string& key) {
    return decode_json_string(raw_field(node, key));
  }

  static std::string normalize_type(std::string name) {
    const std::size_t generic = name.find('<');
    if (generic != std::string::npos) name.resize(generic);
    if (name == "ціле" || name == "цілий" || name == "integer" || name == "int")
      return "integer";
    if (name == "дробове" || name == "дробовий" || name == "float" || name == "double")
      return "float";
    if (name == "число" || name == "числовий" || name == "number" || name == "numeric")
      return "number";
    if (name == "u32" || name == "uint32") return "u32";
    if (name == "текст" || name == "рядок" || name == "string" || name == "text")
      return "text";
    if (name == "логічне" || name == "логічний" || name == "булевий" || name == "bool")
      return "bool";
    if (name == "список" || name == "list") return "list";
    if (name == "словник" || name == "dict") return "dict";
    if (name == "байтовий_буфер" || name == "byte_buffer") return "byte_buffer";
    if (name == "нічого" || name == "порожній" || name == "void") return "nothing";
    return name.empty() || name == "null" ? "unknown" : name;
  }

  static bool numeric(const std::string& type) {
    return type == "integer" || type == "float" || type == "number" || type == "unknown";
  }

  static bool compatible(const std::string& expected, const std::string& actual) {
    if (expected == "unknown" || actual == "unknown" || expected == actual) return true;
    if (expected == "number") return numeric(actual);
    if (expected == "float") return actual == "integer" || actual == "number";
    return false;
  }

  bool known_type(const std::string& type) const {
    return type == "unknown" || type == "integer" || type == "float" ||
           type == "number" || type == "u32" || type == "text" || type == "bool" ||
           type == "list" || type == "dict" || type == "byte_buffer" || type == "nothing" ||
           class_names_.find(type) != class_names_.end();
  }

  // Істинно, якщо жоден шлях керування не може нормально продовжитися після цього вузла. / True when no control-flow path can continue normally past this node.
  // Return повертає значення, а raise завершує виконання передаванням винятку. / A return produces a value; a raise terminates by propagating an exception.
  // Обидві конструкції задовольняють вимогу відсутності завершення функції без результату. / Both satisfy the function's no-fallthrough requirement.
  // Break завершує лише найближчий цикл. Не дозволяйте break у вкладеному циклі / A break exits only its nearest loop. Do not let a break in a nested
  // створювати враження, що зовнішній цикл із постійною умовою може завершитися звичайно. / loop make an enclosing constant-true loop appear able to fall through.
  static bool contains_break_for_loop(const Node* node) {
    if (!node) return false;
    if (node->type == "Break") return true;
    if (node->type == "While" || node->type == "IterableFor") return false;
    for (const auto& field : node->children)
      if (contains_break_for_loop(field.second)) return true;
    for (const Node* statement : node->statements)
      if (contains_break_for_loop(statement)) return true;
    for (const Node* element : node->elements)
      if (contains_break_for_loop(element)) return true;
    return false;
  }

  static bool guarantees_termination(const Node* node) {
    if (!node) return false;
    if (node->type == "Return" || node->type == "Raise") return true;
    if (node->type == "Block") {
      for (const Node* statement : node->statements)
        if (guarantees_termination(statement)) return true;
      return false;
    }
    if (node->type == "If") {
      const Node* then_branch = child(node, "then");
      const Node* else_branch = child(node, "otherwise");
      return else_branch && guarantees_termination(then_branch) &&
             guarantees_termination(else_branch);
    }
    if (node->type == "TryCatch")
      return guarantees_termination(child(node, "attempt")) &&
             guarantees_termination(child(node, "handler"));
    if (node->type == "While") {
      const Node* condition = child(node, "condition");
      const bool always_true = condition && condition->type == "Boolean" &&
                               raw_field(condition, "value") == "true";
      return always_true &&
             !contains_break_for_loop(child(node, "body"));
    }
    return false;
  }

  static const std::unordered_map<std::string, std::string>& english_diagnostics() {
    static const std::unordered_map<std::string, std::string> messages = {
      {"VOLIA_INVALID_MODULE_ALIAS", "Invalid module alias identifier."},
      {"VOLIA_DUPLICATE_MODULE_ALIAS", "This module alias has already been declared."},
      {"VOLIA_INVALID_DECLARATION", "A declaration name cannot be empty."},
      {"VOLIA_DUPLICATE_DECLARATION", "This name is already declared in the current scope."},
      {"VOLIA_VOID_VALUE_USED", "A function without a return value cannot be used as a value."},
      {"VOLIA_UNKNOWN_CLASS_FIELD", "The specified class field does not exist."},
      {"VOLIA_INVALID_MODULE_QUALIFIER", "The qualifier must identify an imported module or object."},
      {"VOLIA_UNKNOWN_MODULE_ALIAS", "The module alias is not known."},
      {"VOLIA_PRIVATE_OR_UNKNOWN_MODULE_VARIABLE", "The variable is missing from the module or is not exported."},
      {"VOLIA_UNKNOWN_NAME", "The name is not defined."},
      {"VOLIA_INCOMPATIBLE_COLLECTION_ITEMS", "The collection contains incompatible element types."},
      {"VOLIA_DICTIONARY_KEY_TYPE", "A dictionary key must be text."},
      {"VOLIA_DUPLICATE_DICTIONARY_KEY", "This dictionary key occurs more than once."},
      {"VOLIA_INVALID_INDEX_TYPE", "A list index must be an integer."},
      {"VOLIA_NOT_INDEXABLE", "The specified type does not support indexing."},
      {"VOLIA_INVALID_OPERATOR_TYPES", "The operator cannot be applied to these operand types."},
      {"VOLIA_DIVISION_BY_ZERO", "Division or remainder by zero is not allowed."},
      {"VOLIA_INCOMPARABLE_TYPES", "The specified types cannot be compared."},
      {"VOLIA_INVALID_ORDER_COMPARISON", "Ordering comparisons support only numbers and text."},
      {"VOLIA_INVALID_CALL_TARGET", "A call must target a function name or qualified module function."},
      {"VOLIA_UNKNOWN_CLASS_METHOD", "The specified class method does not exist."},
      {"VOLIA_PRIVATE_OR_UNKNOWN_MODULE_FUNCTION", "The function is missing from the module or is not exported."},
      {"VOLIA_CONSTRUCTOR_ARGUMENT_COUNT", "This class constructor does not accept arguments."},
      {"VOLIA_AMBIGUOUS_EXPORTED_FUNCTION", "Multiple imported modules export this function; qualify the call."},
      {"VOLIA_ARGUMENT_COUNT_MISMATCH", "The function received an incorrect number of arguments."},
      {"VOLIA_ARGUMENT_TYPE_MISMATCH", "An argument has an incompatible type."},
      {"VOLIA_PRIVATE_FUNCTION_ACCESS", "The function exists in another module but is not exported."},
      {"VOLIA_UNSUPPORTED_EXPRESSION", "This expression node is not supported."},
      {"VOLIA_UNREACHABLE_CODE", "Code after a construct that terminates every execution path is unreachable."},
      {"VOLIA_NESTED_CLASS_UNSUPPORTED", "Class declarations are currently supported only at file scope."},
      {"VOLIA_DUPLICATE_CLASS_MEMBER", "This class member has already been declared."},
      {"VOLIA_UNKNOWN_TYPE", "The declared type is not recognized."},
      {"VOLIA_VOID_FIELD_TYPE", "A class field cannot have the void type."},
      {"VOLIA_INVALID_CLASS_MEMBER", "A class may contain only field and method declarations."},
      {"VOLIA_VOID_VARIABLE_TYPE", "A variable cannot have the void type."},
      {"VOLIA_DECLARATION_TYPE_MISMATCH", "The declared variable type does not match its initial value."},
      {"VOLIA_DUPLICATE_EXPORTED_VARIABLE", "This exported variable has already been declared in the module."},
      {"VOLIA_UNKNOWN_ASSIGNMENT_TARGET", "The assignment target is not a known variable."},
      {"VOLIA_ASSIGNMENT_TYPE_MISMATCH", "The assigned value has an incompatible type."},
      {"VOLIA_INVALID_COMPOUND_ASSIGNMENT", "The compound assignment operator is not valid for these values."},
      {"VOLIA_INVALID_ASSIGNMENT_TARGET", "The assignment target must be a variable, object field, or collection element."},
      {"VOLIA_IMMUTABLE_INDEX_ASSIGNMENT", "An individual character in a text value cannot be modified."},
      {"VOLIA_RETURN_OUTSIDE_FUNCTION", "A return statement is allowed only inside a function."},
      {"VOLIA_RETURN_TYPE_MISMATCH", "The returned value does not match the function's declared result type."},
      {"VOLIA_NON_BOOLEAN_CONDITION", "A condition must have the boolean type."},
      {"VOLIA_NOT_ITERABLE", "A for-loop requires a list, dictionary, or text value."},
      {"VOLIA_LOOP_VARIABLE_SHADOWS_OUTER", "The loop variable conflicts with a name in an outer scope."},
      {"VOLIA_NESTED_FUNCTION_UNSUPPORTED", "Function declarations are currently supported only at file scope."},
      {"VOLIA_STRICT_RETURN_TYPE_REQUIRED", "Strict mode requires an explicit function result type."},
      {"VOLIA_STRICT_PARAMETER_TYPE_REQUIRED", "Strict mode requires an explicit parameter type."},
      {"VOLIA_VOID_PARAMETER_TYPE", "A parameter cannot have the void type."},
      {"VOLIA_MISSING_RETURN", "The function may finish without returning a value."},
      {"VOLIA_LOOP_CONTROL_OUTSIDE_LOOP", "A loop-control statement is allowed only inside a loop."},
      {"VOLIA_UNSUPPORTED_STATEMENT", "This statement node is not supported."},
      {"VOLIA_DUPLICATE_FUNCTION", "This function has already been declared in the same module."},
      {"VOLIA_INVALID_CLASS_DECLARATION", "A class name cannot be empty."},
      {"VOLIA_DUPLICATE_CLASS", "This class has already been declared."}
    };
    return messages;
  }

  [[noreturn]] static void fail(const Node* node, const std::string& code,
                                const std::string& message) {
    const auto translated = english_diagnostics().find(code);
    const std::string bilingual = translated == english_diagnostics().end()
        ? message + " | English: Semantic analysis error."
        : message + " | English: " + translated->second;
    throw Err(code, bilingual, node ? node->start : Pos{1, 1});
  }

  void push_scope() { scopes_.emplace_back(); }
  void pop_scope() { if (!scopes_.empty()) scopes_.pop_back(); }

  std::string lookup(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
      const auto found = it->find(name);
      if (found != it->end()) return found->second;
    }
    return {};
  }

  std::string lookup_current_variable(const std::string& name) const {
    const std::string local = lookup(name);
    if (!local.empty()) return local;
    auto found = module_variables_.find(module_variable_key(current_module_id_, name));
    return found == module_variables_.end() ? std::string{} : found->second;
  }

  void update_current_variable(const std::string& name, const std::string& type) {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
      auto found = it->find(name);
      if (found != it->end()) { found->second = type; return; }
    }
    auto found = module_variables_.find(module_variable_key(current_module_id_, name));
    if (found != module_variables_.end()) found->second = type;
  }

  void update_binding(const std::string& name, const std::string& type) {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
      auto found = it->find(name);
      if (found != it->end()) {
        found->second = type;
        return;
      }
    }
  }

  void declare(const Node* node, const std::string& name, const std::string& type) {
    if (name.empty()) fail(node, "VOLIA_INVALID_DECLARATION", "Порожнє ім'я оголошення");
    if (scopes_.empty()) push_scope();
    if (scopes_.back().find(name) != scopes_.back().end())
      fail(node, "VOLIA_DUPLICATE_DECLARATION",
           "Ім'я «" + name + "» уже оголошено в цій області видимості");
    scopes_.back().emplace(name, type);
  }

  std::string remember(Node* node, const std::string& type) {
    if (node) model_.expression_types[node] = type;
    return type;
  }

  void require_value(const Node* node, const std::string& type) const {
    if (type == "nothing")
      fail(node, "VOLIA_VOID_VALUE_USED",
           "Функція без результату не може використовуватися як значення");
  }

  static std::optional<double> constant_number(const Node* node) {
    if (!node) return std::nullopt;
    if (node->type == "Number") {
      std::string literal = text(node, "raw");
      literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
      try {
        std::size_t consumed = 0;
        const double value = std::stod(literal, &consumed);
        if (consumed != literal.size() || !std::isfinite(value))
          return std::nullopt;
        return value;
      } catch (...) {
        return std::nullopt;
      }
    }
    if (node->type == "Unary") {
      const std::string operation = text(node, "operator");
      if (operation != "+" && operation != "-") return std::nullopt;
      const auto operand = constant_number(child(node, "operand"));
      if (!operand) return std::nullopt;
      const double value = operation == "-" ? -*operand : *operand;
      return std::isfinite(value) ? std::optional<double>(value) : std::nullopt;
    }
    if (node->type == "Binary") {
      const std::string operation = text(node, "operator");
      if (operation != "+" && operation != "-" && operation != "*" &&
          operation != "/" && operation != "%") return std::nullopt;
      const auto left = constant_number(child(node, "left"));
      const auto right = constant_number(child(node, "right"));
      if (!left || !right ||
          ((operation == "/" || operation == "%") && *right == 0.0))
        return std::nullopt;
      double value = 0.0;
      if (operation == "+") value = *left + *right;
      else if (operation == "-") value = *left - *right;
      else if (operation == "*") value = *left * *right;
      else if (operation == "/") value = *left / *right;
      else value = std::fmod(*left, *right);
      return std::isfinite(value) ? std::optional<double>(value) : std::nullopt;
    }
    return std::nullopt;
  }

  std::string infer(Node* node) {
    if (!node) return "nothing";
    const std::string kind = node->type;

    if (kind == "Number") {
      const std::string literal = text(node, "raw");
      return remember(node, literal.find_first_of(".eE") == std::string::npos
                                ? "integer" : "float");
    }
    if (kind == "String") return remember(node, "text");
    if (kind == "Boolean") return remember(node, "bool");
    if (kind == "Member") {
      Node* object = child(node, "object");
      if (object && object->type == "Identifier") {
        const std::string object_name = text(object, "name");
        const std::string object_type =
            object_name == "self" && !active_class_name_.empty()
                ? active_class_name_
                : lookup_current_variable(object_name);
        if (!object_type.empty()) remember(object, object_type);
        auto class_entry = class_fields_.find(object_type);
        if (class_entry != class_fields_.end()) {
          const std::string field_name = text(node, "name");
          auto field = class_entry->second.find(field_name);
          if (field == class_entry->second.end())
            fail(node, "VOLIA_UNKNOWN_CLASS_FIELD",
                 "У класі «" + object_type + "» немає поля «" + field_name + "»");
          return remember(node, field->second);
        }
      }
      if (!object || object->type != "Identifier")
        fail(node, "VOLIA_INVALID_MODULE_QUALIFIER",
             "Кваліфікатор має бути псевдонімом імпортованого модуля");
      const std::string alias = text(object, "name");
      auto alias_entry = module_aliases_.find(
          module_alias_key(node->module_id, alias));
      if (alias_entry == module_aliases_.end())
        fail(node, "VOLIA_UNKNOWN_MODULE_ALIAS",
             "Невідомий псевдонім модуля «" + alias + "»");
      const std::string type = resolve_qualified_variable(
          text(node, "name"), alias_entry->second);
      if (type.empty())
        fail(node, "VOLIA_PRIVATE_OR_UNKNOWN_MODULE_VARIABLE",
             "Змінна «" + text(node, "name") +
             "» відсутня в модулі або не експортується");
      return remember(node, type);
    }
    if (kind == "Identifier") {
      const std::string name = text(node, "name");
      const std::string type = lookup_current_variable(name);
      if (!type.empty()) return remember(node, type);
      if (functions_.find(name) != functions_.end()) return remember(node, "function");
      fail(node, "VOLIA_UNKNOWN_NAME", "Невідоме ім'я «" + name + "»");
    }
    if (kind == "List") {
      std::string element_type = "unknown";
      for (Node* element : node->elements) {
        const std::string current = infer(element);
        require_value(element, current);
        if (element_type == "unknown") element_type = current;
        else if (!compatible(element_type, current) && !compatible(current, element_type))
          fail(element, "VOLIA_INCOMPATIBLE_COLLECTION_ITEMS",
               "Елементи списку мають несумісні типи");
        else if (element_type == "integer" && current == "float")
          element_type = "float";
      }
      return remember(node, "list");
    }
    if (kind == "Dictionary") {
      std::unordered_set<std::string> keys;
      for (Node* entry : node->elements) {
        Node* key = child(entry, "key");
        Node* value = child(entry, "value");
        if (!key || key->type != "String")
          fail(key ? key : entry, "VOLIA_DICTIONARY_KEY_TYPE",
               "Ключ словника має бути текстовим літералом");
        require_value(key, infer(key));
        require_value(value, infer(value));
        const std::string key_value = text(key, "value");
        if (!keys.insert(key_value).second)
          fail(key, "VOLIA_DUPLICATE_DICTIONARY_KEY",
               "Ключ словника «" + key_value + "» повторюється");
      }
      return remember(node, "dict");
    }
    if (kind == "Index") {
      const std::string base = infer(child(node, "value"));
      const std::string index = infer(child(node, "index"));
      require_value(child(node, "value"), base);
      require_value(child(node, "index"), index);
      if (base == "list" && index != "integer" && index != "unknown")
        fail(node, "VOLIA_INVALID_INDEX_TYPE", "Індекс списку має бути цілим числом");
      if (base == "dict" && index != "text" && index != "unknown")
        fail(node, "VOLIA_DICTIONARY_KEY_TYPE", "Ключ словника має бути текстом");
      if (base != "list" && base != "dict" && base != "text" && base != "unknown")
        fail(node, "VOLIA_NOT_INDEXABLE", "Індексування не підтримується для типу «" + base + "»");
      return remember(node, base == "text" ? "text" : "unknown");
    }
    if (kind == "Unary") {
      const std::string op = text(node, "operator");
      const std::string operand = infer(child(node, "operand"));
      require_value(child(node, "operand"), operand);
      if (op == "~") {
        if (operand != "u32" && operand != "unknown")
          fail(node, "VOLIA_INVALID_U32_OPERATOR", "Оператор ~ потребує u32");
        return remember(node, "u32");
      }
      if (op == "не" || op == "!") {
        if (operand != "bool" && operand != "unknown")
          fail(node, "VOLIA_INVALID_OPERATOR_TYPES",
               "Логічне заперечення потребує логічного операнда");
        return remember(node, "bool");
      }
      if (!numeric(operand))
        fail(node, "VOLIA_INVALID_OPERATOR_TYPES",
             "Числовий унарний оператор потребує числа");
      return remember(node, operand);
    }
    if (kind == "Binary") {
      const std::string op = text(node, "operator");
      const std::string left = infer(child(node, "left"));
      const std::string right = infer(child(node, "right"));
      require_value(child(node, "left"), left);
      require_value(child(node, "right"), right);
      if ((op == "/" || op == "%") &&
          constant_number(child(node, "right")).value_or(1.0) == 0.0)
        fail(child(node, "right"), "VOLIA_DIVISION_BY_ZERO",
             "Ділення або остача від ділення на нуль неможливі");
      if (op == "і" || op == "або" || op == "&&" || op == "||") {
        if ((left != "bool" && left != "unknown") ||
            (right != "bool" && right != "unknown"))
          fail(node, "VOLIA_INVALID_OPERATOR_TYPES",
               "Логічні оператори потребують логічних операндів");
        return remember(node, "bool");
      }
      if (op == "==" || op == "!=" || op == "<" || op == "<=" ||
          op == ">" || op == ">=") {
        const bool both_numeric = numeric(left) && numeric(right);
        if (!both_numeric && left != right && left != "unknown" && right != "unknown")
          fail(node, "VOLIA_INCOMPARABLE_TYPES",
               "Порівнюються несумісні типи «" + left + "» і «" + right + "»");
        if ((op == "<" || op == "<=" || op == ">" || op == ">=") &&
            !both_numeric && left != "text" && left != "u32" && left != "unknown")
          fail(node, "VOLIA_INVALID_ORDER_COMPARISON",
               "Оператори порядкового порівняння підтримують лише числа й текст");
        return remember(node, "bool");
      }
      if (op == "+" && left == "text" && right == "text")
        return remember(node, "text");
      if (op == "+" && left == "list" && right == "list")
        return remember(node, "list");
      if (left == "u32" || right == "u32") {
        if (left != "u32" || right != "u32" ||
            (op != "+" && op != "-" && op != "*" && op != "&" &&
             op != "|" && op != "^" && op != "<<" && op != ">>"))
          fail(node, "VOLIA_INVALID_U32_OPERATOR",
               "Операції u32 потребують два значення u32 та підтримують арифметику, бітові операції й зсуви");
        return remember(node, "u32");
      }
      if (!numeric(left) || !numeric(right))
        fail(node, "VOLIA_INVALID_OPERATOR_TYPES",
             "Арифметичний оператор «" + op + "» потребує числових операндів");
      if (op == "%" && (left == "float" || right == "float"))
        fail(node, "VOLIA_INVALID_OPERATOR_TYPES",
             "Оператор '%' потребує цілих операндів");
      // Нативне середовище зберігає числові результати як double; піднесення цілого числа до степеня / Native runtime stores numeric results as double; integer exponentiation
      // може дати дробовий результат (наприклад, 2 ** -1). / may still produce a fractional result (for example, 2 ** -1).
      if (op == "**" || op == "/") return remember(node, "float");
      if (left == "float" || right == "float" || left == "number" || right == "number")
        return remember(node, "float");
      return remember(node, "integer");
    }
    if (kind == "Call") {
      Node* callee = child(node, "callee");
      if (!callee || (callee->type != "Identifier" && callee->type != "Member"))
        fail(node, "VOLIA_INVALID_CALL_TARGET",
             "Виклик має використовувати ім'я функції або псевдонім.модульна_функція");
      const bool qualified = callee->type == "Member";
      std::string name;
      const FunctionSignature* qualified_function = nullptr;
      bool object_method = false;
      std::string receiver;
      const FunctionSignature* object_method_signature = nullptr;
      if (qualified) {
        Node* object = child(callee, "object");
        if (!object || object->type != "Identifier")
          fail(callee, "VOLIA_INVALID_MODULE_QUALIFIER",
               "Кваліфікатор має бути змінною об'єкта або псевдонімом модуля");
        receiver = text(object, "name");
        const std::string receiver_type =
            receiver == "self" && !active_class_name_.empty()
                ? active_class_name_ : lookup_current_variable(receiver);
        auto class_entry = class_methods_.find(receiver_type);
        name = text(callee, "name");
        if (class_entry != class_methods_.end()) {
          auto method = class_entry->second.find(name);
          if (method == class_entry->second.end())
            fail(node, "VOLIA_UNKNOWN_CLASS_METHOD",
                 "У класі «" + receiver_type + "» немає методу «" + name + "»");
          object_method = true;
          object_method_signature = &method->second;
          remember(object, receiver_type);
        } else {
          const auto alias_entry =
              module_aliases_.find(module_alias_key(node->module_id, receiver));
          if (alias_entry == module_aliases_.end())
            fail(callee, "VOLIA_INVALID_MODULE_QUALIFIER",
                 "Кваліфікатор не є екземпляром класу або псевдонімом імпорту");
          qualified_function = resolve_qualified_function(name, alias_entry->second);
          if (!qualified_function)
            fail(node, "VOLIA_PRIVATE_OR_UNKNOWN_MODULE_FUNCTION",
                 "Функція «" + name + "» відсутня в модулі або не експортується");
        }
      } else {
        name = text(callee, "name");
      }
      if (!qualified && class_names_.find(name) != class_names_.end()) {
        if (!node->elements.empty())
          fail(node, "VOLIA_CONSTRUCTOR_ARGUMENT_COUNT",
               "Конструктор класу «" + name + "» наразі не приймає аргументів");
        return remember(node, name);
      }
      std::vector<std::string> arguments;
      for (Node* argument : node->elements) {
        const std::string argument_type = infer(argument);
        require_value(argument, argument_type);
        arguments.push_back(argument_type);
      }
      bool private_match = false;
      bool ambiguous = false;
      const FunctionSignature* function = object_method
          ? object_method_signature
          : (qualified ? qualified_function
                       : resolve_function(name, private_match, ambiguous));
      if (ambiguous)
        fail(node, "VOLIA_AMBIGUOUS_EXPORTED_FUNCTION",
             "Кілька імпортованих модулів експортують функцію «" + name +
             "». Потрібні простори імен або псевдоніми імпорту");
      if (function) {
        if (arguments.size() != function->parameters.size())
          fail(node, "VOLIA_ARGUMENT_COUNT_MISMATCH",
               "Функція «" + name + "» очікує " +
               std::to_string(function->parameters.size()) + " аргументів");
        for (std::size_t i = 0; i < arguments.size(); ++i) {
          if (!compatible(function->parameters[i], arguments[i]))
            fail(node, "VOLIA_ARGUMENT_TYPE_MISMATCH",
                 "Аргумент " + std::to_string(i + 1) +
                 " функції «" + name + "» має несумісний тип");
        }
        return remember(node, function->result);
      }
      if (private_match)
        fail(node, "VOLIA_PRIVATE_FUNCTION_ACCESS",
             "Функція «" + name + "» існує в іншому модулі, але не експортується");
      const auto builtin = builtins().find(name);
      if (builtin != builtins().end()) {
        const BuiltinSignature& signature = builtin->second;
        if (arguments.size() < signature.minimum_arguments ||
            arguments.size() > signature.maximum_arguments)
          fail(node, "VOLIA_ARGUMENT_COUNT_MISMATCH",
               "Вбудована функція «" + name + "» отримала неправильну кількість аргументів");
        for (std::size_t i = 0; i < arguments.size() &&
                                !signature.parameter_types.empty(); ++i) {
          const std::size_t type_index =
              (std::min)(i, signature.parameter_types.size() - 1);
          const std::string& expected = signature.parameter_types[type_index];
          if (!expected.empty() && !compatible(expected, arguments[i]))
            fail(node, "VOLIA_ARGUMENT_TYPE_MISMATCH",
                 "Аргумент " + std::to_string(i + 1) +
                 " вбудованої функції «" + name + "» має несумісний тип");
        }
        return remember(node, signature.result);
      }
      return remember(node, "unknown");
    }

    fail(node, "VOLIA_UNSUPPORTED_EXPRESSION",
         "Непідтримуваний вузол виразу «" + kind + "»");
  }

  void check_block(Node* block, bool create_scope = true) {
    if (!block) return;
    ++block_depth_;
    if (create_scope) push_scope();
    bool returned = false;
    const std::size_t previous_module_id = current_module_id_;
    for (Node* statement : block->statements) {
      if (statement) current_module_id_ = statement->module_id;
      if (returned)
        fail(statement, "VOLIA_UNREACHABLE_CODE",
             "Недоступний код після конструкції, що завершує всі шляхи виконання");
      check_statement(statement);
      // Оператор робить наступний код недосяжним, якщо кожен шлях керування / A statement makes following code unreachable when every control-flow
      // через нього повертає результат, а не лише коли оператором є окремий Return. / path through it returns, not only when the statement is a bare Return.
      if (guarantees_termination(statement)) returned = true;
    }
    current_module_id_ = previous_module_id;
    if (create_scope) pop_scope();
    --block_depth_;
  }

  void check_statement(Node* node) {
    if (!node) return;
    const std::string kind = node->type;

    if (kind == "Class") {
      if (block_depth_ != 1)
        fail(node, "VOLIA_NESTED_CLASS_UNSUPPORTED",
             "Оголошення класів наразі дозволені лише на верхньому рівні файлу");
      Node* body = child(node, "body");
      const std::string class_name = text(node, "name");
      std::unordered_set<std::string> members;
      auto& field_types = class_fields_[class_name];
      if (body) {
        for (Node* member : body->statements) {
          if (member && member->type == "Field") {
            const std::string field_name = text(member, "name");
            const std::string field_type = normalize_type(text(member, "declaredType"));
            field_types.emplace(field_name, field_type);
          } else if (member && member->type == "Function") {
            FunctionSignature signature;
            signature.result = normalize_type(text(member, "declaredReturnType"));
            for (Node* parameter : member->elements)
              signature.parameters.push_back(
                  normalize_type(text(parameter, "declaredType")));
            class_methods_[class_name].emplace(text(member, "name"),
                                               std::move(signature));
          }
        }
        const std::string previous_class = active_class_name_;
        active_class_name_ = class_name;
        for (Node* member : body->statements) {
          if (!member) continue;
          if (member->type == "Field") {
            const std::string name = text(member, "name");
            const std::string declared = normalize_type(text(member, "declaredType"));
            if (!members.insert(name).second)
              fail(member, "VOLIA_DUPLICATE_CLASS_MEMBER",
                   "Член класу «" + name + "» оголошено повторно");
            if (!known_type(declared))
              fail(member, "VOLIA_UNKNOWN_TYPE",
                   "Невідомий тип поля «" + text(member, "declaredType") + "»");
            if (declared == "nothing")
              fail(member, "VOLIA_VOID_FIELD_TYPE",
                   "Поле класу не може мати тип «нічого»");
          } else if (member->type == "Function") {
            const std::string name = text(member, "name");
            if (!members.insert(name).second)
              fail(member, "VOLIA_DUPLICATE_CLASS_MEMBER",
                   "Член класу «" + name + "» оголошено повторно");
            // Повторно використовуємо перевірку звичайних функцій для параметрів методів, / Reuse the regular function checker for method parameters,
            // оголошених типів результату, шляхів повернення та операторів тіла методу. / declared return types, return paths and method-body statements.
            // Методи поки не додаються до глобального простору імен функцій. / Methods are not yet added to the global function namespace.
            const unsigned saved_block_depth = block_depth_;
            block_depth_ = 1;
            check_statement(member);
            block_depth_ = saved_block_depth;
          } else {
            fail(member, "VOLIA_INVALID_CLASS_MEMBER",
                 "У класі дозволені лише оголошення полів і методів");
          }
        }
        active_class_name_ = previous_class;
      }
      return;
    }

    if (kind == "Let") {
      const std::string name = text(node, "name");
      const std::string declared = normalize_type(text(node, "declaredType"));
      if (!known_type(declared))
        fail(node, "VOLIA_UNKNOWN_TYPE", "Невідомий тип змінної «" + text(node, "declaredType") + "»");
      if (declared == "nothing")
        fail(node, "VOLIA_VOID_VARIABLE_TYPE", "Змінна не може мати тип «нічого»");
      const std::string actual = infer(child(node, "value"));
      require_value(child(node, "value"), actual);
      if (!compatible(declared, actual))
        fail(node, "VOLIA_DECLARATION_TYPE_MISMATCH",
             "Змінна «" + name + "» оголошена як «" + declared +
             "», але отримано «" + actual + "»");
      const std::string resolved_type = declared == "unknown" ? actual : declared;
      if (block_depth_ == 1) {
        const std::string key = module_variable_key(node->module_id, name);
        if (!module_variables_.emplace(key, resolved_type).second)
          fail(node, "VOLIA_DUPLICATE_DECLARATION",
               "Змінну «" + name + "» уже оголошено у цьому модулі");
      } else {
        declare(node, name, resolved_type);
      }
      if (raw_field(node, "exported") == "true") {
        const std::string key = module_variable_key(node->module_id, name);
        if (!exported_module_variables_.emplace(key, resolved_type).second)
          fail(node, "VOLIA_DUPLICATE_EXPORTED_VARIABLE",
               "Експортовану змінну «" + name + "» оголошено повторно в модулі");
      }
      return;
    }
    if (kind == "Assign") {
      Node* target = child(node, "target");
      const std::string actual = infer(child(node, "value"));
      require_value(child(node, "value"), actual);
      if (target && target->type == "Identifier") {
        const std::string name = text(target, "name");
        const std::string expected = lookup_current_variable(name);
        if (expected.empty())
          fail(target, "VOLIA_UNKNOWN_ASSIGNMENT_TARGET",
               "Не можна присвоїти значення невідомій змінній «" + name + "»");
        // Генератор IR читає визначений тип цілі для інструкцій оновлення, / The IR generator reads the target's inferred type for update
        // тому записуємо його, хоча цілі присвоювання не є / instructions, so record it even though assignment targets are not
        // звичайними виразами-значеннями. / ordinary value expressions.
        remember(target, expected);
        const std::string op = text(node, "operator");
        if (op == "=") {
          if (!compatible(expected, actual))
            fail(node, "VOLIA_ASSIGNMENT_TYPE_MISMATCH",
                 "Присвоєне значення має тип «" + actual +
                 "», очікувався «" + expected + "»");
          if (expected == "unknown" && actual != "unknown")
            update_current_variable(name, actual);
        } else {
          const bool concatenable =
              op == "+=" && expected == actual &&
              (expected == "text" || expected == "list");
          if (!concatenable && (!numeric(expected) || !numeric(actual)))
            fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
                 "Складене присвоювання потребує сумісних числових значень; '+=' також підтримує два тексти або два списки");
          if (expected == "integer" && actual == "float")
            fail(node, "VOLIA_ASSIGNMENT_TYPE_MISMATCH",
                 "Дробове значення не можна присвоїти змінній цілого типу");
          if (op == "**=" && expected == "integer")
            fail(node, "VOLIA_ASSIGNMENT_TYPE_MISMATCH",
                 "Оператор **= може дати дробовий результат; змінна повинна мати тип «дійсне»");
          if (op == "%=" &&
              (expected == "float" || actual == "float"))
            fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
                 "Оператор '%=' потребує цілих числових значень");
        }
      } else if (target && target->type == "Member") {
        Node* object = child(target, "object");
        if (!object || object->type != "Identifier")
          fail(target, "VOLIA_INVALID_ASSIGNMENT_TARGET",
               "Поле об'єкта має бути доступне через змінну або self");
        const std::string object_name = text(object, "name");
        const std::string object_type =
            object_name == "self" && !active_class_name_.empty()
                ? active_class_name_
                : lookup_current_variable(object_name);
        if (class_fields_.find(object_type) == class_fields_.end())
          fail(target, "VOLIA_INVALID_ASSIGNMENT_TARGET",
               "Ціль присвоювання не є екземпляром відомого класу");
        const std::string expected = infer(target);
        const std::string op = text(node, "operator");
        if (op == "=") {
          if (!compatible(expected, actual))
            fail(node, "VOLIA_ASSIGNMENT_TYPE_MISMATCH",
                 "Поле має тип «" + expected +
                 "», але присвоюється значення типу «" + actual + "»");
        } else {
          const bool concatenable =
              op == "+=" && expected == actual &&
              (expected == "text" || expected == "list");
          if (!concatenable && (!numeric(expected) || !numeric(actual)))
            fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
                 "Складене присвоювання поля потребує сумісних числових значень");
          if (expected == "integer" && actual == "float")
            fail(node, "VOLIA_ASSIGNMENT_TYPE_MISMATCH",
                 "Дробове значення не можна присвоїти полю цілого типу");
          if (op == "%=" &&
              (expected == "float" || actual == "float"))
            fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
                 "Оператор '%=' потребує цілих числових значень");
        }
      } else if (target && target->type == "Index") {
        const std::string base = infer(child(target, "value"));
        infer(target);
        const std::string op = text(node, "operator");
        if (base == "text")
          fail(node, "VOLIA_IMMUTABLE_INDEX_ASSIGNMENT",
               "Не можна змінювати окремий символ текстового значення");
        if (op != "=" && op != "+=" && op != "-=" && op != "*=" &&
            op != "/=" && op != "%=" && op != "**=")
          fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
               "Непідтримуваний оператор складеного присвоювання");
        if (op != "=" && !numeric(actual))
          fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
               "Складене присвоювання елементу колекції потребує числового значення");
        if (op == "%=" && actual != "integer" && actual != "unknown")
          fail(node, "VOLIA_INVALID_COMPOUND_ASSIGNMENT",
               "Оператор '%=' потребує цілого числового значення");
      } else {
        fail(node, "VOLIA_INVALID_ASSIGNMENT_TARGET",
             "Ціль присвоювання має бути змінною або елементом колекції");
      }
      return;
    }
    if (kind == "ExpressionStatement") { infer(child(node, "expression")); return; }
    if (kind == "Print") {
      for (Node* arg : node->elements) require_value(arg, infer(arg));
      return;
    }
    if (kind == "Return") {
      if (function_depth_ == 0)
        fail(node, "VOLIA_RETURN_OUTSIDE_FUNCTION",
             "Команда «повернути» дозволена лише всередині функції");
      Node* value = child(node, "value");
      const std::string actual = value ? infer(value) : "nothing";
      if (value) require_value(value, actual);
      if (!compatible(expected_return_, actual))
        fail(node, "VOLIA_RETURN_TYPE_MISMATCH",
             "Функція має повертати «" + expected_return_ +
             "», але повертає «" + actual + "»");
      return;
    }
    if (kind == "If" || kind == "While") {
      const std::string condition = infer(child(node, "condition"));
      require_value(child(node, "condition"), condition);
      if (condition != "bool" && condition != "unknown")
        fail(node, "VOLIA_NON_BOOLEAN_CONDITION", "Умова має мати логічний тип");
      if (kind == "While") {
        ++loop_depth_;
        check_block(child(node, "body"));
        --loop_depth_;
      } else {
        check_block(child(node, "then"));
        Node* otherwise = child(node, "otherwise");
        if (otherwise && otherwise->type == "Block") check_block(otherwise);
        else if (otherwise) check_statement(otherwise);
      }
      return;
    }
    if (kind == "IterableFor") {
      const std::string iterable = infer(child(node, "iterable"));
      require_value(child(node, "iterable"), iterable);
      if (iterable != "list" && iterable != "dict" && iterable != "text" &&
          iterable != "unknown")
        fail(node, "VOLIA_NOT_ITERABLE",
             "Цикл «для» потребує списку, словника або тексту");
      const std::string loop_variable = text(node, "name");
      if (!lookup(loop_variable).empty())
        fail(node, "VOLIA_LOOP_VARIABLE_SHADOWS_OUTER",
             "Змінна циклу «" + loop_variable +
             "» уже існує у зовнішній області видимості; виберіть інше ім'я");
      push_scope();
      declare(node, loop_variable, "unknown");
      ++loop_depth_;
      check_block(child(node, "body"));
      --loop_depth_;
      pop_scope();
      return;
    }
    if (kind == "Function") {
      if (block_depth_ != 1)
        fail(node, "VOLIA_NESTED_FUNCTION_UNSUPPORTED",
             "Оголошення функцій наразі дозволені лише на верхньому рівні файлу");
      const std::string old_return = expected_return_;
      const unsigned old_loop_depth = loop_depth_;
      expected_return_ = normalize_type(text(node, "declaredReturnType"));
      if (strict_types_ && expected_return_ == "unknown")
        fail(node, "VOLIA_STRICT_RETURN_TYPE_REQUIRED",
             "Строгий режим: функція повинна явно оголосити тип результату через «-> Тип»");
      if (!known_type(expected_return_))
        fail(node, "VOLIA_UNKNOWN_TYPE", "Невідомий тип результату функції «" + text(node, "declaredReturnType") + "»");
      loop_depth_ = 0;
      ++function_depth_;
      push_scope();
      if (!active_class_name_.empty())
        declare(node, "self", active_class_name_);
      for (Node* parameter : node->elements) {
        const std::string name = text(parameter, "name");
        const std::string type = normalize_type(text(parameter, "declaredType"));
        if (strict_types_ && type == "unknown")
          fail(parameter, "VOLIA_STRICT_PARAMETER_TYPE_REQUIRED",
               "Строгий режим: параметр повинен мати явний тип");
        if (!known_type(type))
          fail(parameter, "VOLIA_UNKNOWN_TYPE", "Невідомий тип параметра «" + text(parameter, "declaredType") + "»");
        if (type == "nothing")
          fail(parameter, "VOLIA_VOID_PARAMETER_TYPE", "Параметр не може мати тип «нічого»");
        declare(parameter, name, type);
      }
      Node* body = child(node, "body");
      check_block(body);
      if (expected_return_ != "unknown" && expected_return_ != "nothing" &&
          !guarantees_termination(body))
        fail(node, "VOLIA_MISSING_RETURN",
             "Функція «" + text(node, "name") + "» може завершитися без повернення значення");
      pop_scope();
      --function_depth_;
      loop_depth_ = old_loop_depth;
      expected_return_ = old_return;
      return;
    }
    if (kind == "TryCatch") {
      check_block(child(node, "attempt"));
      push_scope();
      declare(node, text(node, "errorName"), "text");
      check_block(child(node, "handler"));
      pop_scope();
      return;
    }
    if (kind == "Raise") {
      Node* value = child(node, "value");
      require_value(value, infer(value));
      return;
    }
    if (kind == "Break" || kind == "Continue") {
      if (loop_depth_ == 0)
        fail(node, "VOLIA_LOOP_CONTROL_OUTSIDE_LOOP",
             "Команда циклу дозволена лише всередині циклу");
      return;
    }
    if (kind == "Pass" || kind == "Import") return;
    fail(node, "VOLIA_UNSUPPORTED_STATEMENT",
         "Непідтримуваний вузол оператора «" + kind + "»");
  }

  void collect_functions(Node* root) {
    if (!root) return;
    for (Node* node : root->statements) {
      if (!node || node->type != "Function") continue;
      const std::string name = text(node, "name");
      FunctionSignature signature;
      for (Node* parameter : node->elements)
        signature.parameters.push_back(normalize_type(text(parameter, "declaredType")));
      signature.result = normalize_type(text(node, "declaredReturnType"));
      signature.module_id = node->module_id;
      signature.exported = raw_field(node, "exported") == "true";
      auto& overloads = functions_[name];
      for (const FunctionSignature& existing : overloads)
        if (existing.module_id == signature.module_id)
          fail(node, "VOLIA_DUPLICATE_FUNCTION",
               "Функцію «" + name + "» оголошено повторно в одному модулі");
      overloads.push_back(std::move(signature));
    }
  }

public:
  explicit SemanticAnalyzer(bool strict_types = false)
      : strict_types_(strict_types) {}

  const Model& analyze(Node* root) {
    scopes_.clear();
    functions_.clear();
    module_aliases_.clear();
    exported_module_variables_.clear();
    module_variables_.clear();
    class_names_.clear();
    class_fields_.clear();
    class_methods_.clear();
    active_class_name_.clear();
    model_.expression_types.clear();
    expected_return_ = "unknown";
    function_depth_ = 0;
    loop_depth_ = 0;
    block_depth_ = 0;
    current_module_id_ = root ? root->module_id : 0;
    push_scope();
    collect_module_aliases(root);
    if (root) {
      for (Node* node : root->statements) {
        if (!node || node->type != "Class") continue;
        const std::string name = text(node, "name");
        if (name.empty())
          fail(node, "VOLIA_INVALID_CLASS_DECLARATION", "Порожнє ім'я класу");
        if (!class_names_.insert(name).second)
          fail(node, "VOLIA_DUPLICATE_CLASS",
               "Клас «" + name + "» оголошено повторно");
      }
    }
    if (root) {
      // Попередньо оголошуємо всі поля класів і сигнатури методів перед перевіркою / Predeclare every class field and method signature before checking any
      // тіла класу. Це дозволяє посилатися на класи, оголошені пізніше у файлі. / class body. This permits references to classes declared later in a file.
      for (Node* node : root->statements) {
        if (!node || node->type != "Class") continue;
        const std::string class_name = text(node, "name");
        Node* body = child(node, "body");
        if (!body) continue;
        for (Node* member : body->statements) {
          if (!member) continue;
          if (member->type == "Field") {
            class_fields_[class_name].emplace(
                text(member, "name"),
                normalize_type(text(member, "declaredType")));
          } else if (member->type == "Function") {
            FunctionSignature signature;
            signature.result =
                normalize_type(text(member, "declaredReturnType"));
            for (Node* parameter : member->elements)
              signature.parameters.push_back(
                  normalize_type(text(parameter, "declaredType")));
            class_methods_[class_name].emplace(
                text(member, "name"), std::move(signature));
          }
        }
      }
    }
    collect_functions(root);

    // Оголошення верхнього рівня обробляються в порядку появи. Сигнатури функцій / Top-level declarations are processed in source order. Function signatures
    // оголошуються заздалегідь, що дозволяє викликати функції незалежно від порядку. / are predeclared, allowing calls between functions regardless of order.
    check_block(root, false);
    pop_scope();
    return model_;
  }

  const Model& model() const { return model_; }
};
