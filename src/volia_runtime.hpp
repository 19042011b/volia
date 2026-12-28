#pragma once
#include <filesystem>
#include <unordered_map>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <variant>
#include <algorithm>
#include <vector>
#include <fstream>
#include <iostream>
#include <sstream>
#include <cstring>
#include <cstdint>
#include <limits>
#include <random>
#include "volia_runtime_core.hpp"
#include "volia_u32.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <process.h>
#endif

// Thread-local last filesystem error used by runtime built-ins. / Потоково-локальна остання помилка файлових вбудованих функцій.
static thread_local std::string volia_last_fs_error;

#ifdef VOLIA_GUI_ENABLED
#include "volia_gui/volia_gui_bindings.hpp"
#endif

#ifdef VOLIA_AI_ENABLED
#include "volia_ai/tensor.hpp"
#endif
#ifdef VOLIA_AI_ENABLED
using GpuBufferRef = volia_ai_gpu::GpuBufferRef;
#endif

// Лексування тексту у COMPACT формат 'тип:start:len' для підсвічування.
// Примітка: цей helper доступний у рантаймі Volia (C++) і через generated headers.

#include "volia_lexer.hpp"
#include "volia_parser.hpp"
#include "volia_indent.hpp"
struct RuntimeValue;
struct RuntimeObject;
using ObjectRef = std::shared_ptr<RuntimeObject>;
using ValueRef = std::shared_ptr<RuntimeValue>;
using ArrayStorage = std::vector<ValueRef, volia::runtime::ContextAllocator<ValueRef>>;
using DictValue = std::pair<const std::string, ValueRef>;
using DictStorage = std::map<std::string, ValueRef, std::less<std::string>,
    volia::runtime::ContextAllocator<DictValue>>;
using ArrayRef = std::shared_ptr<ArrayStorage>;
using ByteBufferRef = std::shared_ptr<volia::runtime::ByteBuffer>;
using DictRef = std::shared_ptr<DictStorage>;

#ifdef VOLIA_GUI_ENABLED
// RAII-обгортка для нативного вікна: звільняє ресурси автоматично,
// when the last window reference leaves scope. / коли останнє посилання на вікно зникає з областей видимості.
struct GuiWindow {
    void* handle;
    explicit GuiWindow(void* h) : handle(h) {}
    ~GuiWindow() { if (!handle) return; auto* h = static_cast<volia::gui::WindowHandle*>(handle); volia::gui::volia_gui_close_window(h); delete h; handle = nullptr; }
    GuiWindow(const GuiWindow&) = delete;
    GuiWindow& operator=(const GuiWindow&) = delete;
};
using WindowRef = std::shared_ptr<GuiWindow>;
#endif

struct RuntimeValue {
#if defined(VOLIA_GUI_ENABLED) && defined(VOLIA_AI_ENABLED)
    std::variant<std::monostate, double, bool, std::string, volia::runtime::U32,
                 ArrayRef, DictRef, ObjectRef, ByteBufferRef, WindowRef, TensorRef, GpuBufferRef> data;
#elif defined(VOLIA_GUI_ENABLED)
    std::variant<std::monostate, double, bool, std::string, volia::runtime::U32,
                 ArrayRef, DictRef, ObjectRef, ByteBufferRef, WindowRef> data;
#elif defined(VOLIA_AI_ENABLED)
    std::variant<std::monostate, double, bool, std::string, volia::runtime::U32,
                 ArrayRef, DictRef, ObjectRef, ByteBufferRef, TensorRef, GpuBufferRef> data;
#else
    std::variant<std::monostate, double, bool, std::string, volia::runtime::U32,
                 ArrayRef, DictRef, ObjectRef, ByteBufferRef> data;
#endif
    RuntimeValue() : data(std::monostate{}) {}
    explicit RuntimeValue(double v) : data(v) {}
    explicit RuntimeValue(bool v) : data(v) {}
    explicit RuntimeValue(std::string v) : data(std::move(v)) {}
    explicit RuntimeValue(volia::runtime::U32 v) : data(v) {}
    explicit RuntimeValue(ArrayRef v) : data(std::move(v)) {}
    explicit RuntimeValue(DictRef v) : data(std::move(v)) {}
    explicit RuntimeValue(ObjectRef v) : data(std::move(v)) {}
    explicit RuntimeValue(ByteBufferRef v) : data(std::move(v)) {}
#ifdef VOLIA_GUI_ENABLED
    explicit RuntimeValue(WindowRef v) : data(std::move(v)) {}
#endif
#ifdef VOLIA_AI_ENABLED
    explicit RuntimeValue(TensorRef v) : data(std::move(v)) {}
    explicit RuntimeValue(GpuBufferRef v) : data(std::move(v)) {}
#endif
};

// Class instance storage. Values are shared so assignment preserves reference semantics. / Сховище екземплярів класів. Значення спільні, тому присвоєння зберігає семантику посилань.
struct RuntimeObject {
    std::string class_name;
    std::unordered_map<std::string, ValueRef> fields;
    std::unordered_map<std::string, std::string> field_types;
};

class Interpreter {
  volia::runtime::Context runtime_context;
  struct Binding { ValueRef value; std::string declared_type; };
  using Env = std::unordered_map<std::string, Binding>;
  std::vector<Env> scopes{Env{}};
  std::unordered_map<std::string, Node*> functions;
  std::unordered_map<std::string, Node*> classes;
  std::vector<std::string> active_loop_vars;
  Node* current_node = nullptr;
  std::filesystem::path current_source_path;
  bool indentation_syntax = false;
  // 1 = currently loading, 2 = successfully loaded. / 1 = завантажується, 2 = успішно завантажено.
  std::unordered_map<std::string, int> module_cache;
  std::vector<std::string> module_load_stack;
  // Imported AST nodes are referenced by the function table after Parser dies. / Таблиця функцій посилається на імпортовані вузли AST після знищення Parser.
  // Retain each parser's arena for the lifetime of this Interpreter. / Зберігай арену кожного парсера протягом життя цього Interpreter.
  std::vector<std::shared_ptr<void>> module_ast_owners;
  std::size_t module_count = 0;
  static constexpr std::size_t MAX_MODULES = 256;
  static constexpr std::uintmax_t MAX_SOURCE_BYTES = 16u * 1024u * 1024u;
  static constexpr std::size_t MAX_COLLECTION_ITEMS = 100000;
  std::size_t executed_nodes = 0;
  std::size_t call_depth = 0;
  static constexpr std::size_t MAX_EXECUTED_NODES = 1000000;
  static constexpr std::size_t MAX_CALL_DEPTH = 256;
  static constexpr std::size_t MAX_LOOP_ITERATIONS = 100000;
  struct ReturnSignal { ValueRef value; Pos position; };
  struct BreakSignal { Pos position; };
  struct ContinueSignal { Pos position; };
  template <typename T, typename... Args>
  std::shared_ptr<T> make_runtime_shared(Args&&... args) {
    return std::allocate_shared<T>(volia::runtime::ContextAllocator<T>(runtime_context),
                                   std::forward<Args>(args)...);
  }
  ValueRef make() { return make_runtime_shared<RuntimeValue>(); }
  ValueRef number(double x) { return make_runtime_shared<RuntimeValue>(x); }
  ValueRef u32(volia::runtime::U32 x) { return make_runtime_shared<RuntimeValue>(x); }
  ValueRef boolean(bool x) { return make_runtime_shared<RuntimeValue>(x); }
  ValueRef string(std::string x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
  ValueRef array(ArrayRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
  ValueRef dictionary(DictRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
  ValueRef object(ObjectRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
  ValueRef byte_buffer(ByteBufferRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
#ifdef VOLIA_GUI_ENABLED
  ValueRef window(WindowRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
#endif
#ifdef VOLIA_AI_ENABLED
  ValueRef tensor(TensorRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
  ValueRef gpu_buffer(GpuBufferRef x) { return make_runtime_shared<RuntimeValue>(std::move(x)); }
#endif

  static const char* english_message(const std::string& code) {
    static const std::unordered_map<std::string, const char*> messages = {
      {"VOLIA_TYPE_ERROR", "Invalid value type or operation."},
      {"VOLIA_COMPARISON_TYPE_MISMATCH", "Values of incompatible types cannot be compared."},
      {"VOLIA_UNKNOWN_VARIABLE", "Unknown variable."},
      {"VOLIA_TYPE_MISMATCH", "The assigned value does not match the declared type."},
      {"VOLIA_INVALID_NUMBER", "The numeric literal is outside the supported range."},
      {"VOLIA_COLLECTION_LIMIT", "The collection item limit was exceeded."},
      {"VOLIA_DICT_KEY_TYPE", "Dictionary keys must be text."},
      {"VOLIA_MEMBER_ACCESS_TYPE", "Member access requires a class instance."},
      {"VOLIA_UNKNOWN_OBJECT_FIELD", "The class instance has no such field."},
      {"VOLIA_KEY_NOT_FOUND", "The dictionary key was not found."},
      {"VOLIA_INVALID_INDEX", "The index must be a valid integer."},
      {"VOLIA_INDEX_OUT_OF_RANGE", "The index is out of range."},
      {"VOLIA_NOT_INDEXABLE", "This value does not support indexing."},
      {"VOLIA_DIVISION_BY_ZERO", "Division by zero."},
      {"VOLIA_METHOD_RECEIVER_TYPE", "A method can only be called on a class instance."},
      {"VOLIA_UNKNOWN_CLASS", "The class was not found."},
      {"VOLIA_UNKNOWN_CLASS_METHOD", "The class does not define this method."},
      {"VOLIA_ARGUMENT_COUNT", "The number of arguments is incorrect."},
      {"VOLIA_CALL_DEPTH_LIMIT", "The maximum method call depth was exceeded."},
      {"VOLIA_UNKNOWN_TYPE", "Unknown type."},
      {"VOLIA_VOID_PARAMETER_TYPE", "A parameter cannot have the void type."},
      {"VOLIA_RETURN_TYPE_MISMATCH", "The returned value does not match the declared return type."},
      {"VOLIA_CONSTRUCTOR_ARGUMENT_COUNT", "The constructor does not accept these arguments."},
      {"VOLIA_VALUE_ERROR", "The supplied value is invalid."},
      {"VOLIA_ASSERTION_FAILED", "The assertion failed."},
      {"VOLIA_RANGE_LIMIT", "The range exceeds the supported limit."},
      {"VOLIA_FILE_READ_FAILED", "Failed to read the file."},
      {"VOLIA_FILE_WRITE_FAILED", "Failed to write the file."},
      {"VOLIA_FILE_APPEND_FAILED", "Failed to append to the file."},
      {"VOLIA_GUI_ERROR", "A GUI operation failed."},
      {"VOLIA_GPU_BUFFER_SIZE", "The GPU buffer size is invalid or exceeds its limit."},
      {"VOLIA_GPU_BUFFER_TYPE", "The GPU buffer type is unsupported."},
      {"VOLIA_GPU_UNAVAILABLE", "GPU support is unavailable."},
      {"VOLIA_GPU_TRANSFER", "GPU data transfer failed."},
      {"VOLIA_GPU_ARGUMENT", "The GPU kernel arguments are invalid."},
      {"VOLIA_GPU_ARGUMENT_TYPE", "The GPU kernel argument type is invalid."},
      {"VOLIA_GPU_LAUNCH_DIMENSIONS", "The GPU launch dimensions are invalid."},
      {"VOLIA_GPU_KERNEL_LAUNCH", "The GPU kernel could not be launched."},
      {"VOLIA_GPU_SYNCHRONIZATION", "GPU synchronization failed."},
      {"VOLIA_UNKNOWN_FUNCTION", "The function was not declared."},
      {"VOLIA_UNSUPPORTED_EXPRESSION", "This expression is not supported."},
      {"VOLIA_IMPORT_PATH_EMPTY", "The import path cannot be empty."},
      {"VOLIA_IMPORT_EXTENSION", "Volia modules must use the .volia extension."},
      {"VOLIA_IMPORT_NOT_FOUND", "The imported module was not found."},
      {"VOLIA_IMPORT_CYCLE", "A cyclic import was detected."},
      {"VOLIA_IMPORT_LIMIT", "The module limit was exceeded."},
      {"VOLIA_SOURCE_READ_FAILED", "Failed to read the source file."},
      {"VOLIA_SOURCE_SIZE_LIMIT", "The source file exceeds the size limit."},
      {"VOLIA_DUPLICATE_VARIABLE", "The variable is already declared in this scope."},
      {"VOLIA_INVALID_ASSIGNMENT_TARGET", "The assignment target is not valid."},
      {"VOLIA_MEMBER_ASSIGNMENT_TYPE", "The assigned value does not match the field type."},
      {"VOLIA_UNKNOWN_OPERATOR", "Unknown assignment operator."},
      {"VOLIA_ITERABLE_REQUIRED", "A list or range is required for iteration."},
      {"VOLIA_EXECUTION_LIMIT", "The execution limit was exceeded."},
      {"VOLIA_UNSUPPORTED_STATEMENT", "This statement is not supported."}
    };
    const auto found = messages.find(code);
    return found == messages.end() ? "Runtime operation failed." : found->second;
  }

  [[noreturn]] void fail(const std::string& code, const std::string& message) const {
    Pos p = current_node ? current_node->start : Pos{};
    throw RuntimeFault(code, message + " | English: " + english_message(code), p);
  }
  void tick(Node* n) {
    current_node = n;
    if (!runtime_context.tick_node())
      fail(runtime_context.error.code, runtime_context.error.message);
    ++executed_nodes;
  }
  struct ScopeGuard {
    std::vector<Env>& scopes;
    explicit ScopeGuard(std::vector<Env>& s) : scopes(s) { scopes.emplace_back(); }
    ~ScopeGuard() { scopes.pop_back(); }
    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
  };
  struct CallDepthGuard {
    std::size_t& depth;
    explicit CallDepthGuard(std::size_t& d) : depth(d) { ++depth; }
    ~CallDepthGuard() { --depth; }
    CallDepthGuard(const CallDepthGuard&) = delete;
    CallDepthGuard& operator=(const CallDepthGuard&) = delete;
  };
  static std::string field(const Node* n, const std::string& key) {
    for (const auto& p : n->raw) if (p.first == key) return p.second;
    return "null";
  }
  static Node* child(const Node* n, const std::string& key) {
    for (const auto& p : n->children) if (p.first == key) return p.second;
    return nullptr;
  }
  static std::string unquote(const std::string& s) {
    if (s.size() < 2 || s.front() != '"' || s.back() != '"') return s;
    std::string out;
    for (size_t i = 1; i + 1 < s.size(); ++i) {
      if (s[i] == '\\' && i + 2 < s.size()) {
        char c = s[++i];
        switch (c) { case 'n': out += '\n'; break; case 'r': out += '\r'; break;
          case 't': out += '\t'; break; default: out += c; break; }
      } else out += s[i];
    }
    return out;
  }
  static std::string decode_string_literal(const std::string& token) {
    if (token.size() < 2 || (token.front() != '"' && token.front() != '\'') ||
        token.back() != token.front()) return token;
    std::string out;
    out.reserve(token.size() - 2);
    for (std::size_t i = 1; i + 1 < token.size(); ++i) {
      char c = token[i];
      if (c != '\\' || i + 2 >= token.size()) {
        out += c;
        continue;
      }
      c = token[++i];
      switch (c) {
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case '0': out += '\0'; break;
        case '\\': out += '\\'; break;
        case '"': out += '"'; break;
        case '\'': out += '\''; break;
        default: out += c; break;
      }
    }
    return out;
  }
  static std::string value_type(const ValueRef& v) {
    if (std::holds_alternative<std::monostate>(v->data)) return "нічого";
    if (std::holds_alternative<double>(v->data)) return "число";
    if (std::holds_alternative<volia::runtime::U32>(v->data)) return "u32";
    if (std::holds_alternative<bool>(v->data)) return "логічне значення";
    if (std::holds_alternative<std::string>(v->data)) return "текст";
    if (std::holds_alternative<ArrayRef>(v->data)) return "список";
    if (std::holds_alternative<DictRef>(v->data)) return "словник";
    if (std::holds_alternative<ObjectRef>(v->data)) return "об'єкт";
    if (std::holds_alternative<ByteBufferRef>(v->data)) return "байтовий буфер";
#ifdef VOLIA_GUI_ENABLED
    if (std::holds_alternative<WindowRef>(v->data)) return "вікно";
#endif
#ifdef VOLIA_AI_ENABLED
    if (std::holds_alternative<TensorRef>(v->data)) return "тензор";
#endif
    return "невідомий тип";
  }
  static std::string normalize_type(std::string name) {
    if (name == "число" || name == "числовий" || name == "number") return "number";
     if (name == "u32" || name == "uint32") return "u32";
    if (name == "текст" || name == "рядок" || name == "string" || name == "text") return "text";
    if (name == "логічне" || name == "логічний" || name == "булевий" || name == "bool") return
      "bool";
    if (name == "список" || name == "list") return "list";
    if (name == "словник" || name == "dict") return "dict";
    if (name == "байтовий_буфер" || name == "byte_buffer") return "byte_buffer";
    if (name == "нічого" || name == "порожній" || name == "void") return "void";
    return "invalid:" + name;
  }
  static bool matches_type(const ValueRef& v, const std::string& declared) {
    if (auto instance = std::get_if<ObjectRef>(&v->data)) {
      if (!*instance) return false;
      const std::string class_name = declared.rfind("invalid:", 0) == 0
        ? declared.substr(8) : declared;
      return (*instance)->class_name == class_name;
    }
    if (declared == "number") return std::holds_alternative<double>(v->data);
    if (declared == "u32") return std::holds_alternative<volia::runtime::U32>(v->data);
    if (declared == "text") return std::holds_alternative<std::string>(v->data);
    if (declared == "bool") return std::holds_alternative<bool>(v->data);
    if (declared == "list") return std::holds_alternative<ArrayRef>(v->data);
    if (declared == "dict") return std::holds_alternative<DictRef>(v->data);
    if (declared == "byte_buffer") return std::holds_alternative<ByteBufferRef>(v->data);
    if (declared == "void") return std::holds_alternative<std::monostate>(v->data);
    return false;
  }
  double as_number(const ValueRef& v) {
    if (auto p = std::get_if<double>(&v->data)) return *p;
    fail("VOLIA_TYPE_ERROR", "Для цієї операції потрібне число, отримано " + value_type(v));
  }
  static bool truthy(const ValueRef& v) {
    if (std::holds_alternative<std::monostate>(v->data)) return false;
    if (auto p = std::get_if<bool>(&v->data)) return *p;
    if (auto p = std::get_if<double>(&v->data)) return *p != 0.0 && !std::isnan(*p);
    if (auto p = std::get_if<volia::runtime::U32>(&v->data)) return p->value != 0u;
    if (auto p = std::get_if<std::string>(&v->data)) return !p->empty();
    if (auto p = std::get_if<ArrayRef>(&v->data)) return !(*p)->empty();
    if (auto p = std::get_if<DictRef>(&v->data)) return !(*p)->empty();
    if (auto p = std::get_if<ByteBufferRef>(&v->data)) return *p && !(*p)->empty();
    return false;
  }
  static std::string display(const ValueRef& v) {
    if (std::holds_alternative<std::monostate>(v->data)) return "null";
    if (auto p = std::get_if<bool>(&v->data)) return *p ? "true" : "false";
    if (auto p = std::get_if<volia::runtime::U32>(&v->data)) return std::to_string(p->value);
    if (auto p = std::get_if<std::string>(&v->data)) return *p;
    if (auto p = std::get_if<ArrayRef>(&v->data)) { std::string out = "["; for (size_t
      i=0;i<(*p)->size();++i) { if(i) out += ", "; out += display((*p)->at(i)); } return out + "]";
        }
    if (auto object = std::get_if<ObjectRef>(&v->data)) return *object ? "<об'єкт " + (*object)->class_name + ">" : "<порожній об'єкт>";
    if (auto p = std::get_if<ByteBufferRef>(&v->data)) return *p ? "<байтовий буфер " + std::to_string((*p)->size()) + ">" : "<порожній байтовий буфер>";
    if (auto p = std::get_if<DictRef>(&v->data)) { std::string out = "{"; bool first = true; for
      (const auto& kv : **p) { if (!first) out += ", "; first = false; out += kv.first +
        ": " + display(kv.second); } return out + "}"; }
#ifdef VOLIA_GUI_ENABLED
    if (std::holds_alternative<WindowRef>(v->data)) return "<вікно>";
#endif
#ifdef VOLIA_AI_ENABLED
    if (std::holds_alternative<TensorRef>(v->data)) return "<тензор>";
#endif
    std::ostringstream o; o << std::setprecision(15) << std::get<double>(v->data); return o.str();
  }
  static int comparable_type(const ValueRef& v) {
    if (std::holds_alternative<std::monostate>(v->data)) return 0;
    if (std::holds_alternative<double>(v->data)) return 1;
     if (std::holds_alternative<volia::runtime::U32>(v->data)) return 6;
    if (std::holds_alternative<bool>(v->data)) return 2;
    if (std::holds_alternative<std::string>(v->data)) return 3;
    if (std::holds_alternative<ArrayRef>(v->data)) return 4;
    if (std::holds_alternative<DictRef>(v->data)) return 5;
    if (std::holds_alternative<ByteBufferRef>(v->data)) return 7;
    return 0;
  }
  bool equal_values(const ValueRef& a, const ValueRef& b) {
    const int at = comparable_type(a), bt = comparable_type(b);
    if (at != 0 && bt != 0 && at != bt)
      fail("VOLIA_COMPARISON_TYPE_MISMATCH", "Порівнюються значення несумісних типів");
    if (a->data.index() != b->data.index()) return false;
    if (std::holds_alternative<std::monostate>(a->data)) return true;
    if (auto x = std::get_if<double>(&a->data)) return *x == std::get<double>(b->data);
    if (auto x = std::get_if<volia::runtime::U32>(&a->data)) return x->value == std::get<volia::runtime::U32>(b->data).value;
    if (auto x = std::get_if<bool>(&a->data)) return *x == std::get<bool>(b->data);
    if (auto x = std::get_if<std::string>(&a->data)) return *x == std::get<std::string>(b->data);
    if (auto x = std::get_if<ArrayRef>(&a->data)) {
      const auto& left = **x;
      const auto& right = **std::get_if<ArrayRef>(&b->data);
      if (left.size() != right.size()) return false;
      for (std::size_t i = 0; i < left.size(); ++i)
        if (!equal_values(left[i], right[i])) return false;
      return true;
    }
    if (auto x = std::get_if<DictRef>(&a->data)) {
      const auto& left = **x; const auto& right = **std::get_if<DictRef>(&b->data);
      if (left.size() != right.size()) return false;
      for (const auto& kv : left) { auto it = right.find(kv.first); if (it == right.end() ||
        !equal_values(kv.second, it->second)) return false; }
      return true;
    }
    return false;
  }
  ValueRef lookup(const std::string& name) {
    for (auto i = scopes.rbegin(); i != scopes.rend(); ++i) {
      auto f = i->find(name); if (f != i->end()) return f->second.value;
    }
    fail("VOLIA_UNKNOWN_VARIABLE", "Невідома змінна: " + name);
  }
  void assign(const std::string& name, ValueRef v) {
    for (auto i = scopes.rbegin(); i != scopes.rend(); ++i) {
      auto f = i->find(name); if (f != i->end()) {
        if (!f->second.declared_type.empty() && !matches_type(v, f->second.declared_type))
          fail("VOLIA_TYPE_MISMATCH", "Не можна присвоїти значення типу '" + value_type(v) +
            "' змінній з оголошеним типом '" + f->second.declared_type + "'");
        f->second.value = std::move(v); return;
      }
    }
    fail("VOLIA_UNKNOWN_VARIABLE", "Невідома змінна: " + name);
  }
  ValueRef eval(Node* n) {
    if (!n) return make();
    tick(n);
    if (n->type == "Number") {
      try { return number(std::stod(unquote(field(n, "raw")))); }
      catch (const std::exception&) { fail("VOLIA_INVALID_NUMBER",
        "Числовий літерал виходить за межі підтримуваного діапазону"); }
    }
    if (n->type == "String")
      return string(decode_string_literal(unquote(field(n, "value"))));
    if (n->type == "Boolean") return boolean(field(n, "value") == "true");
    if (n->type == "List") {
      if (n->elements.size() > MAX_COLLECTION_ITEMS)
        fail("VOLIA_COLLECTION_LIMIT", "Список перевищує ліміт у 100000 елементів");
      auto values = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
      for (Node* item : n->elements) {
        values->push_back(eval(item));
      }
      return array(values);
    }
    if (n->type == "Dictionary") {
      if (n->elements.size() > MAX_COLLECTION_ITEMS)
        fail("VOLIA_COLLECTION_LIMIT", "Словник перевищує ліміт у 100000 елементів");
      auto values = make_runtime_shared<DictStorage>(std::less<std::string>{}, volia::runtime::ContextAllocator<DictValue>(runtime_context));
      for (Node* entry : n->elements) {
        ValueRef key = eval(child(entry, "key"));
        current_node = entry;
        auto text_key = std::get_if<std::string>(&key->data);
        if (!text_key) fail("VOLIA_DICT_KEY_TYPE", "Ключ словника має бути текстом");
        (*values)[*text_key] = eval(child(entry, "value"));
      }
      return dictionary(values);
    }
    if (n->type == "Member") {
      ValueRef receiver = eval(child(n, "object"));
      current_node = n;
      auto instance = std::get_if<ObjectRef>(&receiver->data);
      if (!instance || !*instance)
        fail("VOLIA_MEMBER_ACCESS_TYPE", "Доступ до поля можливий лише через об'єкт класу");
      const std::string member_name = unquote(field(n, "name"));
      auto member = (*instance)->fields.find(member_name);
      if (member == (*instance)->fields.end())
        fail("VOLIA_UNKNOWN_OBJECT_FIELD", "Об'єкт класу '" + (*instance)->class_name +
          "' не має поля '" + member_name + "'");
      return member->second;
    }
    if (n->type == "Index") {
      auto v = eval(child(n, "value"));
      auto index_value = eval(child(n, "index"));
      current_node = n;
      if (auto d = std::get_if<DictRef>(&v->data)) {
        auto key = std::get_if<std::string>(&index_value->data);
        if (!key) fail("VOLIA_DICT_KEY_TYPE", "Ключ словника має бути текстом");
        auto it = (*d)->find(*key);
        if (it == (*d)->end())
          fail("VOLIA_KEY_NOT_FOUND", "Ключ словника не знайдено: " + *key);
        return it->second;
      }
      // Q2 (рішення автора, 2026-10-30): негативний індекс — від кінця
      // (еталон volia.cpp:368/372); неціле → контрольована помилка.
      double raw_index = as_number(index_value);
      if (!std::isfinite(raw_index) || std::floor(raw_index) != raw_index)
        fail("VOLIA_INVALID_INDEX", "Індекс має бути цілим числом");
      if (auto a = std::get_if<ArrayRef>(&v->data)) {
        const double n = static_cast<double>((*a)->size());
        const double adjusted = raw_index < 0.0 ? raw_index + n : raw_index;
        if (adjusted < 0.0 || adjusted >= n)
          fail("VOLIA_INDEX_OUT_OF_RANGE", "Індекс списку поза межами");
        return (*a)->at(static_cast<size_t>(adjusted));
      }
      if (auto st = std::get_if<std::string>(&v->data)) {
        std::vector<std::string> chars;
        for (std::size_t i = 0; i < st->size();) {
          unsigned char c = static_cast<unsigned char>((*st)[i]);
          std::size_t len = (c < 0x80 ? 1 : (c < 0xE0 ? 2 : (c < 0xF0 ? 3 : 4)));
          if (i + len > st->size()) len = 1;
          chars.push_back(st->substr(i, len));
          i += len;
        }
        const double n = static_cast<double>(chars.size());
        const double adjusted = raw_index < 0.0 ? raw_index + n : raw_index;
        if (adjusted < 0.0 || adjusted >= n)
          fail("VOLIA_INDEX_OUT_OF_RANGE", "Індекс рядка поза межами");
        return string(chars[static_cast<size_t>(adjusted)]);
      }
      fail("VOLIA_NOT_INDEXABLE", "Значення не підтримує індексування");
    }
    if (n->type == "Identifier") return lookup(unquote(field(n, "name")));
    if (n->type == "Unary") {
      auto v = eval(child(n, "operand")); current_node = n; auto op = unquote(field(n, "operator"));
      if (op == "не" || op == "!") return boolean(!truthy(v));
      if (op == "~") {
        const auto* value = std::get_if<volia::runtime::U32>(&v->data);
        if (!value) fail("VOLIA_U32_OPERATOR_TYPE_MISMATCH", "Оператор ~ потребує u32");
        return u32(value->bit_not());
      }
      if (op == "-") return number(-as_number(v));
      if (op == "+") return number(as_number(v));
    }
    if (n->type == "Binary") {
      auto op = unquote(field(n, "operator")); auto l = eval(child(n, "left"));
      if (op == "і" || op == "&&") return truthy(l) ? boolean(truthy(eval(child(n, "right")))) :
        boolean(false);
      if (op == "або" || op == "||") return truthy(l) ? boolean(true) : boolean(truthy(eval(child(n,
        "right"))));
      auto r = eval(child(n, "right"));
      current_node = n;
      const auto* left_u32 = std::get_if<volia::runtime::U32>(&l->data);
      const auto* right_u32 = std::get_if<volia::runtime::U32>(&r->data);
      const bool u32_comparison = op == "==" || op == "!=" || op == "<" ||
        op == "<=" || op == ">" || op == ">=";
      if ((left_u32 || right_u32) && !u32_comparison) {
        if (!left_u32 || !right_u32)
          fail("VOLIA_U32_OPERATOR_TYPE_MISMATCH", "Операції u32 потребують два операнди типу u32");
        if (op == "+") return u32(left_u32->wrapping_add(*right_u32));
        if (op == "-") return u32(left_u32->wrapping_sub(*right_u32));
        if (op == "*") return u32(left_u32->wrapping_mul(*right_u32));
        if (op == "&") return u32(left_u32->bit_and(*right_u32));
        if (op == "|") return u32(left_u32->bit_or(*right_u32));
        if (op == "^") return u32(left_u32->bit_xor(*right_u32));
        if (op == "<<") return u32(left_u32->shift_left(right_u32->value));
        if (op == ">>") return u32(left_u32->shift_right(right_u32->value));
        fail("VOLIA_U32_OPERATOR_UNSUPPORTED", "Непідтримуваний оператор u32");
      }
      if (op == "+") {
        if (std::holds_alternative<std::string>(l->data) ||
          std::holds_alternative<std::string>(r->data))
          return string(display(l) + display(r));
        if (auto left = std::get_if<ArrayRef>(&l->data)) {
          if (auto right = std::get_if<ArrayRef>(&r->data)) {
            auto joined = make_runtime_shared<ArrayStorage>(**left, volia::runtime::ContextAllocator<ValueRef>(runtime_context));
            joined->insert(joined->end(), (**right).begin(), (**right).end());
            return array(joined);
          }
        }
        return number(as_number(l) + as_number(r));
      }
      if (op == "-") return number(as_number(l) - as_number(r));
      if (op == "*") return number(as_number(l) * as_number(r));
      if (op == "/") { double d = as_number(r); if (d == 0) fail("VOLIA_DIVISION_BY_ZERO",
        "Ділення на нуль"); return number(as_number(l) / d); }
      if (op == "%") { double d = as_number(r); if (d == 0) fail("VOLIA_DIVISION_BY_ZERO",
        "Ділення на нуль"); return number(std::fmod(as_number(l), d)); }
      if (op == "**") return number(std::pow(as_number(l), as_number(r)));
      if (op == "==" || op == "!=") {
        bool eq = equal_values(l, r);
        return boolean(op == "==" ? eq : !eq);
      }
      if (auto lu = std::get_if<volia::runtime::U32>(&l->data)) {
        auto ru = std::get_if<volia::runtime::U32>(&r->data);
        if (!ru) fail("VOLIA_COMPARISON_TYPE_MISMATCH", "Порівнюються значення несумісних типів");
        if (op == "<") return boolean(lu->value < ru->value);
        if (op == "<=") return boolean(lu->value <= ru->value);
        if (op == ">") return boolean(lu->value > ru->value);
        if (op == ">=") return boolean(lu->value >= ru->value);
      }
      if (auto ls = std::get_if<std::string>(&l->data)) {
        if (auto rs = std::get_if<std::string>(&r->data)) {
          if (op == "<") return boolean(*ls < *rs);
          if (op == "<=") return boolean(*ls <= *rs);
          if (op == ">") return boolean(*ls > *rs);
          if (op == ">=") return boolean(*ls >= *rs);
        }
      }
      if (op == "<") return boolean(as_number(l) < as_number(r));
      if (op == "<=") return boolean(as_number(l) <= as_number(r));
      if (op == ">") return boolean(as_number(l) > as_number(r));
      if (op == ">=") return boolean(as_number(l) >= as_number(r));
    }
    if (n->type == "Call") {
      Node* callee = child(n, "callee");
      std::vector<ValueRef> arguments;
      arguments.reserve(n->elements.size());
      for (Node* argument : n->elements) arguments.push_back(eval(argument));
      current_node = n;
      if (callee && callee->type == "Member") {
        ValueRef receiver = eval(child(callee, "object"));
        current_node = callee;
        auto instance = std::get_if<ObjectRef>(&receiver->data);
        if (!instance || !*instance)
          fail("VOLIA_METHOD_RECEIVER_TYPE", "Метод можна викликати лише для об'єкта класу");
        const std::string method_name = unquote(field(callee, "name"));
        auto class_it = classes.find((*instance)->class_name);
        if (class_it == classes.end())
          fail("VOLIA_UNKNOWN_CLASS", "Клас об'єкта '" + (*instance)->class_name + "' не знайдено");
        Node* class_body = child(class_it->second, "body");
        Node* method = nullptr;
        if (class_body && class_body->type == "Block") {
          for (Node* member : class_body->statements) {
            if (member && member->type == "Function" &&
                unquote(field(member, "name")) == method_name) {
              method = member;
              break;
            }
          }
        }
        if (!method)
          fail("VOLIA_UNKNOWN_CLASS_METHOD", "Клас '" + (*instance)->class_name +
            "' не має методу '" + method_name + "'");
        if (method->elements.size() != arguments.size())
          fail("VOLIA_ARGUMENT_COUNT", "Метод '" + method_name + "' очікує " +
            std::to_string(method->elements.size()) + " аргумент(ів)");
        if (call_depth >= MAX_CALL_DEPTH)
          fail("VOLIA_CALL_DEPTH_LIMIT", "Перевищено ліміт вкладеності викликів методів (256)");
        CallDepthGuard depth_guard(call_depth);
        ScopeGuard scope_guard(scopes);
        scopes.back()["self"] = Binding{receiver, (*instance)->class_name};
        for (std::size_t i = 0; i < method->elements.size(); ++i) {
          std::string declared = unquote(field(method->elements[i], "declaredType"));
          if (declared != "null" && !declared.empty()) {
            declared = normalize_type(declared);
            if (declared.rfind("invalid:", 0) == 0) {
              const std::string class_name = declared.substr(8);
              if (classes.find(class_name) != classes.end()) declared = class_name;
              else fail("VOLIA_UNKNOWN_TYPE", "Невідомий тип параметра: " + class_name);
            }
            if (declared == "void")
              fail("VOLIA_VOID_PARAMETER_TYPE", "Параметр не може мати тип «нічого»");
            if (!matches_type(arguments[i], declared))
              fail("VOLIA_TYPE_MISMATCH", "Параметр методу '" +
                unquote(field(method->elements[i], "name")) +
                "' має несумісний тип '" + value_type(arguments[i]) + "'");
          } else declared.clear();
          scopes.back()[unquote(field(method->elements[i], "name"))] =
            Binding{arguments[i], declared};
        }
        ValueRef result = make();
        Node* body = child(method, "body");
        try {
          if (body && body->type == "Block") {
            for (Node* statement : body->statements) execute(statement);
          } else execute(body);
        } catch (const ReturnSignal& returned) {
          result = returned.value;
        }
        std::string return_type = unquote(field(method, "declaredReturnType"));
        if (return_type != "null" && !return_type.empty()) {
          return_type = normalize_type(return_type);
          if (return_type.rfind("invalid:", 0) == 0) {
            const std::string class_name = return_type.substr(8);
            if (classes.find(class_name) != classes.end()) return_type = class_name;
            else fail("VOLIA_UNKNOWN_TYPE", "Невідомий тип результату методу: " +
              class_name);
          }
          if (!matches_type(result, return_type))
            fail("VOLIA_RETURN_TYPE_MISMATCH", "Метод '" + method_name +
              "' повернув значення типу '" + value_type(result) +
              "', що не відповідає оголошеному типу '" + return_type + "'");
        }
        return result;
      }
      if (callee && callee->type == "Identifier") {
        std::string name = unquote(field(callee, "name"));
        auto class_it = classes.find(name);
        if (class_it != classes.end()) {
          if (!arguments.empty())
            fail("VOLIA_CONSTRUCTOR_ARGUMENT_COUNT",
              "Конструктор класу '" + name + "' поки не приймає аргументів");
          auto instance = make_runtime_shared<RuntimeObject>();
          instance->class_name = name;
          Node* class_body = child(class_it->second, "body");
          if (class_body && class_body->type == "Block") {
            for (Node* member : class_body->statements) {
              if (!member || member->type != "Field") continue;
              const std::string field_name = unquote(field(member, "name"));
              const std::string declared = normalize_type(
                unquote(field(member, "declaredType")));
              ValueRef initial = make();
              if (declared == "number") initial = number(0.0);
              else if (declared == "text") initial = string("");
              else if (declared == "bool") initial = boolean(false);
              else if (declared == "list") {
                auto values = make_runtime_shared<ArrayStorage>(
                  volia::runtime::ContextAllocator<ValueRef>(runtime_context));
                initial = array(values);
              } else if (declared == "dict") {
                auto values = make_runtime_shared<DictStorage>(
                  std::less<std::string>{},
                  volia::runtime::ContextAllocator<DictValue>(runtime_context));
                initial = dictionary(values);
              }
              instance->fields[field_name] = initial;
              instance->field_types[field_name] = declared;
            }
          }
          return object(instance);
        }
        if (name == "порожньо" || name == "null") {
          if (!arguments.empty()) fail("VOLIA_ARGUMENT_COUNT",
            "Функція 'порожньо' не приймає аргументів");
          return make();
        }
        // Collection and text built-ins share one contract in the new runtime. / Вбудовані функції колекцій і тексту використовують спільний контракт у новому runtime.
        if (functions.find(name) == functions.end()) {
          auto arity = [&](std::size_t expected) {
            if (arguments.size() != expected) fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name +
              "' очікує " + std::to_string(expected) + " аргумент(ів)");
          };
          auto arity_range = [&](std::size_t minimum, std::size_t maximum) {
            if (arguments.size() < minimum || arguments.size() > maximum)
              fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name + "' очікує від " +
                std::to_string(minimum) + " до " + std::to_string(maximum) + " аргумент(ів)");
          };
          auto require_list = [&](std::size_t i) -> ArrayRef {
            auto p = i < arguments.size() ? std::get_if<ArrayRef>(&arguments[i]->data) : nullptr;
            if (!p) fail("VOLIA_TYPE_ERROR", "Функція '" + name + "' очікує список");
            return *p;
          };
          auto require_text = [&](std::size_t i) -> const std::string& {
            auto p = i < arguments.size() ? std::get_if<std::string>(&arguments[i]->data) : nullptr;
            if (!p) fail("VOLIA_TYPE_ERROR", "Функція '" + name + "' очікує текст");
            return *p;
          };
#ifdef VOLIA_GUI_ENABLED
          // Returns the native window handle or raises a structured error. / Повертає нативний дескриптор вікна або кидає структуровану помилку.
          auto require_window = [&](std::size_t i) -> void* {
            auto p = i < arguments.size() ? std::get_if<WindowRef>(&arguments[i]->data) : nullptr;
            if (!p || !*p || !(*p)->handle)
              fail("VOLIA_TYPE_ERROR", "Функція '" + name + "' очікує вікно");
            return (*p)->handle;
          };
#endif
          auto utf8_chars = [](const std::string& text) {
            std::vector<std::string> out;
            for (std::size_t i = 0; i < text.size();) {
              unsigned char c = static_cast<unsigned char>(text[i]);
              std::size_t n = c < 0x80 ? 1 : (c < 0xE0 ? 2 : (c < 0xF0 ? 3 : 4));
              if (i + n > text.size()) n = 1;
              out.push_back(text.substr(i, n)); i += n;
            }
            return out;
          };
          if (name == "додати_до_списку" || name == "додати") {
            arity(2); auto list = require_list(0); if (list->size() >= MAX_COLLECTION_ITEMS)
              fail("VOLIA_COLLECTION_LIMIT", "Список перевищує ліміт у 100000 елементів");
                list->push_back(arguments[1]); return arguments[0];
          }
          if (name == "вставити_за_індексом") {
            arity(3);
            auto list = require_list(0);
            const double raw = as_number(arguments[1]);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
              fail("VOLIA_TYPE_ERROR", "Індекс вставки має бути цілим числом");
            if (list->size() >= MAX_COLLECTION_ITEMS)
              fail("VOLIA_COLLECTION_LIMIT", "Список перевищує ліміт у 100000 елементів");
            const double size = static_cast<double>(list->size());
            const double position = raw < 0.0
                ? (raw <= -size ? 0.0 : size + raw)
                : (raw >= size ? size : raw);
            list->insert(list->begin() + static_cast<std::ptrdiff_t>(position), arguments[2]);
            return arguments[0];
          }
          if (name == "видалити_останній") {
            arity(1); auto list = require_list(0); if (list->empty())
              fail("VOLIA_INDEX_OUT_OF_RANGE", "Не можна видалити елемент із порожнього списку");
                auto result = list->back(); list->pop_back(); return result;
          }
          if (name == "очистити") {
            arity(1); if (auto list = std::get_if<ArrayRef>(&arguments[0]->data)) {
              (*list)->clear(); return arguments[0]; }
            if (auto dict = std::get_if<DictRef>(&arguments[0]->data)) { (*dict)->clear(); return
              arguments[0]; }
            fail("VOLIA_TYPE_ERROR", "Функція 'очистити' очікує список або словник");
          }
          if (name == "містить") {
            arity(2);
            if (auto list = std::get_if<ArrayRef>(&arguments[0]->data)) {
              for (const auto& v : **list) {
                if (equal_values(v, arguments[1])) return boolean(true);
              }
              return boolean(false);
            }
            if (auto dict = std::get_if<DictRef>(&arguments[0]->data)) { auto key =
              std::get_if<std::string>(&arguments[1]->data); if (!key) fail("VOLIA_DICT_KEY_TYPE",
                "Ключ словника має бути текстом"); return boolean((*dict)->find(*key) !=
                  (*dict)->end()); }
            if (auto text = std::get_if<std::string>(&arguments[0]->data)) return
              boolean(text->find(require_text(1)) != std::string::npos);
            fail("VOLIA_TYPE_ERROR", "Функція 'містить' очікує текст, список або словник");
          }
          if (name == "елемент_або") {
            arity(3); auto list = require_list(0);
            // Q2 (рішення автора, 2026-10-30): негативні індекси підтримуються
            // за контрактом volia.cpp:282 — -1 означає останній елемент;
            // Out-of-range access after index adjustment returns the fallback value. / Поза діапазоном після зсуву повертається запасне значення.
            double raw_index = as_number(arguments[1]);
            if (!std::isfinite(raw_index) || std::floor(raw_index) != raw_index)
              fail("VOLIA_INVALID_INDEX", "Індекс має бути цілим числом");
            const double size = static_cast<double>(list->size());
            const double adjusted = raw_index < 0.0 ? raw_index + size : raw_index;
            if (adjusted < 0.0 || adjusted >= size) return arguments[2];
            return list->at(static_cast<std::size_t>(adjusted));
          }
          if (name == "обернути_список" || name == "відсортувати" || name == "перший_або" || name ==
            "останній_або" || name == "перший" || name == "останній" || name == "зріз" || name ==
              "видалити_за_індексом") {
            if (name == "перший" || name == "останній") arity(1);
            else if (name == "зріз" || name == "видалити_за_індексом") arity(name == "зріз" ? 3 :
              2);
            else arity(name == "перший_або" || name == "останній_або" ? 2 : 1);
            // перший/останній працюють і з текстом (еталон volia.cpp:289–290):
            // повертають перший/останній UTF-8 символ.
            if ((name == "перший" || name == "останній") &&
              std::holds_alternative<std::string>(arguments[0]->data)) {
              const auto& st = std::get<std::string>(arguments[0]->data);
              if (st.empty()) fail("VOLIA_INDEX_OUT_OF_RANGE", name == "перший" ?
                "Не можна отримати перший символ порожнього тексту" :
                "Не можна отримати останній символ порожнього тексту");
              auto chars = utf8_chars(st);
              return string(name == "перший" ? chars.front() : chars.back());
            }
            if (name == "обернути_список" &&
                std::holds_alternative<std::string>(arguments[0]->data)) {
              auto chars = utf8_chars(std::get<std::string>(arguments[0]->data));
              std::reverse(chars.begin(), chars.end());
              std::string reversed;
              for (const auto& character : chars) reversed += character;
              return string(std::move(reversed));
            }
            auto list = require_list(0);
            if (name == "перший" || name == "перший_або") {
              if (list->empty()) {
                if (name == "перший_або") return arguments[1];
                fail("VOLIA_INDEX_OUT_OF_RANGE", "Порожній список не має першого елемента");
              }
              return list->front();
            }
            if (name == "останній" || name == "останній_або") {
              if (list->empty()) {
                if (name == "останній_або") return arguments[1];
                fail("VOLIA_INDEX_OUT_OF_RANGE", "Порожній список не має останнього елемента");
              }
              return list->back();
            }
            if (name == "обернути_список") { auto result =
              make_runtime_shared<ArrayStorage>(*list, volia::runtime::ContextAllocator<ValueRef>(runtime_context)); std::reverse(result->begin(),
                result->end()); return array(result); }
            if (name == "відсортувати") {
              auto result = make_runtime_shared<ArrayStorage>(*list, volia::runtime::ContextAllocator<ValueRef>(runtime_context));
              if (!result->empty()) { int t = comparable_type(result->front()); for (const auto& v :
                *result) if (comparable_type(v) != t || (t != 1 && t != 3)) fail("VOLIA_TYPE_ERROR",
                  "Функція 'відсортувати' підтримує список лише з чисел або лише з тексту");
                std::sort(result->begin(), result->end(), [&](const ValueRef& a, const ValueRef& b)
                  { if (t == 1) return std::get<double>(a->data) < std::get<double>(b->data); return
                    std::get<std::string>(a->data) < std::get<std::string>(b->data); }); }
              return array(result);
            }
            // Q2 (2026-10-30): негативний індекс від кінця; нормування —
            // як в еталоні volia.cpp:292 (обрізання без помилки, зворотні
            // межі дають порожній список). Повернення — каноніка new
            // (видалений елемент), Q5 рішення мутаторів не змінюється.
            if (name == "зріз") {
              auto adjust_end = [&](std::size_t arg_i) -> std::ptrdiff_t {
                double raw = as_number(arguments[arg_i]);
                if (!std::isfinite(raw) || std::floor(raw) != raw)
                  fail("VOLIA_INVALID_INDEX", "Індекс має бути цілим числом");
                const double n = static_cast<double>(list->size());
                double adjusted = raw < 0.0 ? raw + n : raw;
                adjusted = std::max(0.0, std::min(adjusted, n));
                return static_cast<std::ptrdiff_t>(adjusted);
              };
              std::ptrdiff_t begin = adjust_end(1), end = adjust_end(2);
              if (end < begin) end = begin;
              auto result = make_runtime_shared<ArrayStorage>(list->begin() + begin, list->begin() + end, volia::runtime::ContextAllocator<ValueRef>(runtime_context));
              return array(result);
            }
            // Q2 (2026-10-30): негативний індекс від кінця (еталон volia.cpp:291);
            // An out-of-range index after adjustment produces a controlled error. / Поза межами після зсуву — контрольована помилка.
            double raw_index = as_number(arguments[1]);
            if (!std::isfinite(raw_index) || std::floor(raw_index) != raw_index)
              fail("VOLIA_INVALID_INDEX", "Індекс має бути цілим числом");
            const double n = static_cast<double>(list->size());
            const double adjusted = raw_index < 0.0 ? raw_index + n : raw_index;
            if (adjusted < 0.0 || adjusted >= n)
              fail("VOLIA_INDEX_OUT_OF_RANGE", "Індекс списку поза межами");
            ValueRef result = list->at(static_cast<std::size_t>(adjusted));
                list->erase(list->begin() + static_cast<std::ptrdiff_t>(adjusted)); return result;
          }
          if (name == "текст" || name == "str") { arity(1); return string(display(arguments[0])); }
           if (name == "u32" || name == "uint32") {
             arity(1);
             if (auto existing = std::get_if<volia::runtime::U32>(&arguments[0]->data))
               return u32(*existing);
             auto source = std::get_if<double>(&arguments[0]->data);
             if (!source)
               fail("VOLIA_U32_TYPE_ERROR", "u32() очікує число або значення u32");
             auto converted = volia::runtime::U32::from_number(*source);
             if (!converted)
               fail("VOLIA_U32_RANGE_ERROR", "Значення u32 має бути цілим числом від 0 до 4294967295");
             return u32(*converted);
           }
          if (name == "u32_обертати_праворуч" || name == "u32_обертати_ліворуч") {
            arity(2);
            const auto* value = std::get_if<volia::runtime::U32>(&arguments[0]->data);
            const auto* count = std::get_if<volia::runtime::U32>(&arguments[1]->data);
            if (!value || !count)
              fail("VOLIA_U32_TYPE_ERROR", "Обертання u32 очікує два аргументи u32");
            return u32(name == "u32_обертати_праворуч"
              ? value->rotate_right(count->value)
              : value->rotate_left(count->value));
          }
          if (name == "буфер_зчитати_текст") {
            arity(3);
            const auto* buffer = std::get_if<ByteBufferRef>(&arguments[0]->data);
            if (!buffer || !*buffer) fail("VOLIA_BYTE_BUFFER_TYPE", "Очікується байтовий буфер");
            auto read_index = [&](const ValueRef& value) -> std::size_t {
              const auto* number_value = std::get_if<double>(&value->data);
              if (!number_value || !std::isfinite(*number_value) || *number_value < 0.0 ||
                  std::floor(*number_value) != *number_value ||
                  *number_value >= static_cast<double>(std::numeric_limits<std::size_t>::max()))
                fail("VOLIA_INVALID_INDEX", "Зміщення та довжина мають бути невід'ємними цілими числами");
              return static_cast<std::size_t>(*number_value);
            };
            const std::size_t offset = read_index(arguments[1]);
            const std::size_t count = read_index(arguments[2]);
            if (count > volia::runtime::ByteBuffer::maximum_size)
              fail("VOLIA_BYTE_BUFFER_RANGE", "Завеликий текстовий діапазон");
            if (count > runtime_context.limits.max_single_allocation)
              fail("VOLIA_ALLOCATION_LIMIT", "Текстовий діапазон перевищує ліміт одного виділення пам'яті");
            std::string output(count, '\0');
            if (!(*buffer)->copy_range_to(reinterpret_cast<std::uint8_t*>(output.data()), offset, count))
              fail(runtime_context.error.code, runtime_context.error.message);
            if (!volia::runtime::is_strict_utf8(output))
              fail("VOLIA_UTF8_INVALID", "Діапазон буфера не є коректним UTF-8");
            return string(std::move(output));
          }
          if (name == "байтовий_буфер") {
            arity(0);
            return byte_buffer(make_runtime_shared<volia::runtime::ByteBuffer>(runtime_context));
          }
          if (name == "буфер_додати_байт" || name == "буфер_зчитати" ||
              name == "буфер_записати" || name == "буфер_додати_текст" ||
              name == "буфер_розмір") {
            const std::size_t expected = name == "буфер_додати_байт" || name == "буфер_записати" ? 3 :
              (name == "буфер_зчитати" || name == "буфер_додати_текст" ? 2 : 1);
            arity(expected);
            const auto* buffer = std::get_if<ByteBufferRef>(&arguments[0]->data);
            if (!buffer || !*buffer) fail("VOLIA_BYTE_BUFFER_TYPE", "Очікується байтовий буфер");
            if (name == "буфер_розмір") return number(static_cast<double>((*buffer)->size()));
            if (name == "буфер_додати_байт") {
              const auto* byte = std::get_if<volia::runtime::U32>(&arguments[1]->data);
              if (!byte || byte->value > 255u) fail("VOLIA_BYTE_SEQUENCE_VALUE", "Байт має бути u32 у діапазоні 0..255");
              if (!(*buffer)->append(static_cast<std::uint8_t>(byte->value))) fail(runtime_context.error.code, runtime_context.error.message);
              return arguments[0];
            }
            if (name == "буфер_додати_текст") {
              const auto* value = std::get_if<std::string>(&arguments[1]->data);
              if (!value || !volia::runtime::is_strict_utf8(*value)) fail("VOLIA_UTF8_INVALID", "Очікується коректний UTF-8 текст");
              if (!(*buffer)->append(reinterpret_cast<const std::uint8_t*>(value->data()), value->size()))
                fail(runtime_context.error.code, runtime_context.error.message);
              return arguments[0];
            }
            const auto* index_value = std::get_if<double>(&arguments[1]->data);
            if (!index_value || !std::isfinite(*index_value) || *index_value < 0.0 ||
                std::floor(*index_value) != *index_value ||
                *index_value >= static_cast<double>(std::numeric_limits<std::size_t>::max()))
              fail("VOLIA_INVALID_INDEX", "Індекс має бути невід'ємним цілим числом");
            const auto index = static_cast<std::size_t>(*index_value);
            if (name == "буфер_зчитати") {
              std::uint8_t value = 0;
              if (!(*buffer)->read(index, value)) fail(runtime_context.error.code, runtime_context.error.message);
              return u32(volia::runtime::U32{value});
            }
            const auto* byte = std::get_if<volia::runtime::U32>(&arguments[2]->data);
            if (!byte || byte->value > 255u) fail("VOLIA_BYTE_SEQUENCE_VALUE", "Байт має бути u32 у діапазоні 0..255");
            if (!(*buffer)->write(index, static_cast<std::uint8_t>(byte->value)))
              fail(runtime_context.error.code, runtime_context.error.message);
            return arguments[0];
          }
          if (name == "utf8_байти") {
            arity(1);
            const auto* source = std::get_if<std::string>(&arguments[0]->data);
            if (!source) fail("VOLIA_UTF8_TYPE", "utf8_байти() очікує текст");
            if (!volia::runtime::is_strict_utf8(*source))
              fail("VOLIA_UTF8_INVALID", "Текст містить некоректну послідовність UTF-8");
            if (source->size() > MAX_COLLECTION_ITEMS)
              fail("VOLIA_COLLECTION_LIMIT", "UTF-8 послідовність перевищує ліміт списку");
            auto result = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
            for (const unsigned char byte : *source)
              result->push_back(u32(volia::runtime::U32{byte}));
            return array(result);
          }
          if (name == "текст_з_utf8_байтів") {
            arity(1);
            const auto* source = std::get_if<ArrayRef>(&arguments[0]->data);
            if (!source || !*source) fail("VOLIA_BYTE_SEQUENCE_TYPE", "Очікується список байтів");
            if ((*source)->size() > MAX_COLLECTION_ITEMS)
              fail("VOLIA_COLLECTION_LIMIT", "UTF-8 послідовність перевищує ліміт тексту");
            std::string decoded;
            decoded.reserve((*source)->size());
            for (const auto& item : **source) {
              const auto* byte = std::get_if<volia::runtime::U32>(&item->data);
              if (!byte || byte->value > 255u)
                fail("VOLIA_BYTE_SEQUENCE_VALUE", "Кожен елемент має бути u32 у діапазоні 0..255");
              decoded.push_back(static_cast<char>(byte->value));
            }
            if (!volia::runtime::is_strict_utf8(decoded))
              fail("VOLIA_UTF8_INVALID", "Байтовий список не є коректним UTF-8");
            return string(std::move(decoded));
          }
          if (name == "байти_з_float64") {
            arity(1);
            const auto* source = std::get_if<double>(&arguments[0]->data);
            if (!source) fail("VOLIA_FLOAT64_BYTE_SEQUENCE_TYPE", "байти_з_float64() очікує число");
            if (!std::isfinite(*source)) fail("VOLIA_FLOAT64_NONFINITE", "Для канонічного кодування дозволені лише скінченні числа");
            static_assert(sizeof(double) == sizeof(std::uint64_t) && std::numeric_limits<double>::is_iec559, "IEEE-754 binary64 is required");
            std::uint64_t bits = 0;
            std::memcpy(&bits, source, sizeof(bits));
            auto result = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
            for (int shift = 56; shift >= 0; shift -= 8)
              result->push_back(u32(volia::runtime::U32{static_cast<std::uint32_t>((bits >> shift) & 0xffu)}));
            return array(result);
          }
          if (name == "байти_з_u32") {
            arity(1);
            const auto* source = std::get_if<volia::runtime::U32>(&arguments[0]->data);
            if (!source) fail("VOLIA_BYTE_SEQUENCE_TYPE", "байти_з_u32() очікує u32");
            const auto bytes = source->to_big_endian();
            auto result = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
            for (const auto byte : bytes) result->push_back(u32(volia::runtime::U32{byte}));
            return array(result);
          }
          if (name == "u32_з_байтів") {
            arity(1);
            const auto* source = std::get_if<ArrayRef>(&arguments[0]->data);
            if (!source || !*source || (*source)->size() != 4)
              fail("VOLIA_BYTE_SEQUENCE_LENGTH", "u32_з_байтів() очікує список рівно з 4 байтів");
            std::array<std::uint8_t, 4> bytes{};
            for (std::size_t i = 0; i < 4; ++i) {
              const auto* item = std::get_if<volia::runtime::U32>(&(**source)[i]->data);
              if (!item || item->value > 255u)
                fail("VOLIA_BYTE_SEQUENCE_VALUE", "Кожен елемент має бути u32 у діапазоні 0..255");
              bytes[i] = static_cast<std::uint8_t>(item->value);
            }
            return u32(volia::runtime::U32::from_big_endian(bytes));
          }
          if (name == "байт_додати") {
            arity(2);
            const auto* list = std::get_if<ArrayRef>(&arguments[0]->data);
            const auto* byte = std::get_if<volia::runtime::U32>(&arguments[1]->data);
            if (!list || !*list) fail("VOLIA_BYTE_SEQUENCE_TYPE", "Перший аргумент має бути списком");
            if (!byte || byte->value > 255u) fail("VOLIA_BYTE_SEQUENCE_VALUE", "Байт має бути u32 у діапазоні 0..255");
            if ((*list)->size() >= MAX_COLLECTION_ITEMS) fail("VOLIA_COLLECTION_LIMIT", "Список перевищує ліміт");
            (*list)->push_back(u32(*byte));
            return arguments[0];
          }
          if (name == "байт_зчитати" || name == "байт_записати") {
            arity(name == "байт_зчитати" ? 2 : 3);
            const auto* list = std::get_if<ArrayRef>(&arguments[0]->data);
            if (!list || !*list) fail("VOLIA_BYTE_SEQUENCE_TYPE", "Перший аргумент має бути списком");
            const double raw = as_number(arguments[1]);
            if (!std::isfinite(raw) || std::floor(raw) != raw || raw < 0.0 ||
                raw >= static_cast<double>((*list)->size()))
              fail("VOLIA_BYTE_SEQUENCE_INDEX", "Індекс байта поза межами");
            const auto index = static_cast<std::size_t>(raw);
            if (name == "байт_зчитати") {
              const auto* byte = std::get_if<volia::runtime::U32>(&(**list)[index]->data);
              if (!byte || byte->value > 255u) fail("VOLIA_BYTE_SEQUENCE_VALUE", "Елемент не є байтом 0..255");
              return u32(*byte);
            }
            const auto* byte = std::get_if<volia::runtime::U32>(&arguments[2]->data);
            if (!byte || byte->value > 255u) fail("VOLIA_BYTE_SEQUENCE_VALUE", "Байт має бути u32 у діапазоні 0..255");
            (**list)[index] = u32(*byte);
            return arguments[0];
          }
          if (name == "число" || name == "число_з") {
            // DECISIONS п.85: `число(...)` — явне перетворення; семантика
            // збігається з еталонним volia.cpp: число -> без змін; логічне ->
            // Type mismatch is an error (implicit conversion is forbidden); text uses full parsing. / Помилка типів (неявне перетворення заборонене); текст -> повний
            // with trailing whitespace allowed and finite values required; / парс з допуском завершальних пробілів і вимогою скінченності;
            // lists/dictionaries/null are not converted. / Списки/словники/нічого не перетворюються.
            arity(1);
            if (std::holds_alternative<double>(arguments[0]->data)) return arguments[0];
            if (const auto* value = std::get_if<volia::runtime::U32>(&arguments[0]->data))
              return number(static_cast<double>(value->value));
            if (std::holds_alternative<bool>(arguments[0]->data))
              fail("VOLIA_TYPE_ERROR",
                "Для цієї операції потрібне число, отримано " + value_type(arguments[0]));
            if (auto p = std::get_if<std::string>(&arguments[0]->data)) {
              std::size_t consumed = 0;
              double converted = 0;
              try { converted = std::stod(*p, &consumed); }
              catch (...) {
                fail("VOLIA_VALUE_ERROR", "Не вдалося перетворити значення на число");
              }
              while (consumed < p->size() && std::isspace(static_cast<unsigned char>((*p)[consumed])))
                ++consumed;
              if (consumed != p->size() || !std::isfinite(converted))
                fail("VOLIA_VALUE_ERROR", "Не вдалося перетворити значення на скінченне число");
              return number(converted);
            }
            fail("VOLIA_VALUE_ERROR", "Не вдалося перетворити значення на число");
          }
          if (name == "абсолютне" || name == "абс" || name == "abs") { arity(1); return
            number(std::fabs(as_number(arguments[0]))); }
          if (name == "мінімум" || name == "максимум" || name == "min" || name == "max") {
            if (arguments.empty()) fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name +
              "' очікує щонайменше 1 аргумент");
            double result = as_number(arguments.front());
            for (std::size_t i = 1; i < arguments.size(); ++i) {
              const double value = as_number(arguments[i]);
              result = (name == "мінімум" || name == "min") ? std::min(result, value) :
                std::max(result, value);
            }
            return number(result);
          }
          if (name == "степінь" || name == "pow") { arity(2); return
            number(std::pow(as_number(arguments[0]), as_number(arguments[1]))); }
          if (name == "підлога" || name == "floor") { arity(1); return
            number(std::floor(as_number(arguments[0]))); }
          if (name == "стеля" || name == "ceil") { arity(1); return
            number(std::ceil(as_number(arguments[0]))); }
          if (name == "обмежити") {
            arity(3);
            const double value = as_number(arguments[0]);
            const double low = as_number(arguments[1]);
            const double high = as_number(arguments[2]);
            if (low > high) fail("VOLIA_VALUE_ERROR", "Мінімум не може бути більшим за максимум");
            return number(std::max(low, std::min(value, high)));
          }
          if (name == "перевірити") {
            if (arguments.empty() || arguments.size() > 2)
              fail("VOLIA_ARGUMENT_COUNT",
                "Функція 'перевірити' очікує умову та необов'язкове повідомлення");
            if (!truthy(arguments[0]))
              fail("VOLIA_ASSERTION_FAILED", arguments.size() == 2 ? display(arguments[1]) :
                "Перевірка не пройдена");
            return boolean(true);
          }
          if (name == "випадкове_ціле") {
            arity(2);
            const double lower_value = as_number(arguments[0]);
            const double upper_value = as_number(arguments[1]);
            if (!std::isfinite(lower_value) || !std::isfinite(upper_value) ||
                std::floor(lower_value) != lower_value || std::floor(upper_value) != upper_value ||
                lower_value < static_cast<double>(std::numeric_limits<int>::min()) ||
                lower_value > static_cast<double>(std::numeric_limits<int>::max()) ||
                upper_value < static_cast<double>(std::numeric_limits<int>::min()) ||
                upper_value > static_cast<double>(std::numeric_limits<int>::max()))
              fail("VOLIA_VALUE_ERROR",
                "Межі випадкового цілого мають бути цілими числами в межах int");
            if (lower_value > upper_value)
              fail("VOLIA_VALUE_ERROR", "Мінімум не може бути більшим за максимум");
            static std::mt19937 generator(std::random_device{}());
            return number(static_cast<double>(std::uniform_int_distribution<int>(
                static_cast<int>(lower_value), static_cast<int>(upper_value))(generator)));
          }
          if (name == "корінь" || name == "sqrt" ||
              name == "округлити" || name == "round" ||
              name == "ціла_частина" || name == "знак_числа" ||
              name == "син" || name == "sin" || name == "кос" || name == "cos" ||
              name == "тан" || name == "tan" || name == "лог" || name == "log" ||
              name == "експонента" || name == "exp") {
            arity(1);
            const double x = as_number(arguments[0]);
            if (name == "корінь" || name == "sqrt") {
              if (x < 0)
                fail("VOLIA_VALUE_ERROR",
                  "Не можна обчислити дійсний квадратний корінь від'ємного числа");
              return number(std::sqrt(x));
            }
            if (name == "син" || name == "sin") return number(std::sin(x));
            if (name == "кос" || name == "cos") return number(std::cos(x));
            if (name == "тан" || name == "tan") return number(std::tan(x));
            if (name == "лог" || name == "log") {
              if (x <= 0)
                fail("VOLIA_VALUE_ERROR", "Логарифм потребує додатного аргументу");
              return number(std::log(x));
            }
            if (name == "експонента" || name == "exp") return number(std::exp(x));
            if (name == "округлити" || name == "round") return number(std::round(x));
            if (name == "ціла_частина") return number(std::trunc(x));
            return number(x < 0 ? -1 : (x > 0 ? 1 : 0));
          }
          if (name == "сума" || name == "середнє") {
            arity(1);
            auto list = require_list(0);
            if (name == "середнє" && list->empty())
              fail("VOLIA_VALUE_ERROR", "Середнє порожнього списку не визначено");
            double total = 0;
            for (const auto& v : *list) total += as_number(v);
            return number(name == "сума" ? total : total / static_cast<double>(list->size()));
          }
          if (name == "обрізати") { arity(1); const auto& input = require_text(0); auto first =
            input.find_first_not_of(" \t\r\n"); if (first == std::string::npos) return string("");
              return string(input.substr(first, input.find_last_not_of(" \t\r\n") - first + 1)); }
          if (name == "склеїти_текст") {
            arity(2);
            const auto& separator = require_text(0);
            auto items = require_list(1);
            std::string output;
            for (std::size_t i = 0; i < items->size(); ++i) {
              if (i) output += separator;
              const ValueRef& item = items->at(i);
              const auto* text_item = item ? std::get_if<std::string>(&item->data) : nullptr;
              if (!text_item)
                fail("VOLIA_TYPE_ERROR", "Склеїти текст можна лише зі списку текстових значень");
              output += *text_item;
            }
            return string(std::move(output));
          }
          if (name == "починається_з" || name == "закінчується_на" || name == "позиція" || name ==
            "містить_текст" || name == "замінити" || name == "замінити_текст" || name ==
              "повторити_текст" || name == "розділити") {
            arity((name == "повторити_текст" || name == "розділити") ? 2 : ((name == "замінити" ||
              name == "замінити_текст") ? 3 : 2));
            const auto& input = require_text(0);
            if (name == "починається_з") return boolean(input.rfind(require_text(1), 0) == 0);
            if (name == "закінчується_на") { const auto& suffix = require_text(1); return
              boolean(suffix.size() <= input.size() && input.compare(input.size() - suffix.size(),
                suffix.size(), suffix) == 0); }
            if (name == "позиція" || name == "містить_текст") { const auto& fragment =
              require_text(1); auto at = input.find(fragment); if (name == "містить_текст") return
                boolean(at != std::string::npos); if (at == std::string::npos) return number(-1);
                  return number(static_cast<double>(utf8_chars(input.substr(0, at)).size())); }
            if (name == "замінити" || name == "замінити_текст") {
              const auto& from = require_text(1);
              const auto& to = require_text(2);
              if (from.empty()) return string(input);
              std::string out = input;
              std::size_t at = 0;
              while ((at = out.find(from, at)) != std::string::npos) {
                out.replace(at, from.size(), to);
                at += to.size();
              }
              return string(out);
            }
            if (name == "розділити") {
              const auto& separator = require_text(1);
              auto parts = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
              auto append_part = [&](std::string part) {
                if (parts->size() >= MAX_COLLECTION_ITEMS)
                  fail("VOLIA_COLLECTION_LIMIT", "Список перевищує ліміт у 100000 елементів");
                parts->push_back(string(std::move(part)));
              };
              if (separator.empty()) {
                for (const auto& character : utf8_chars(input)) append_part(character);
              } else {
                std::size_t start = 0;
                std::size_t at = 0;
                while ((at = input.find(separator, start)) != std::string::npos) {
                  append_part(input.substr(start, at - start));
                  start = at + separator.size();
                }
                append_part(input.substr(start));
              }
              return array(parts);
            }
            double count_value = as_number(arguments[1]);
            if (!std::isfinite(count_value) || count_value < 0 ||
                std::floor(count_value) != count_value ||
                count_value > static_cast<double>(MAX_LOOP_ITERATIONS))
              fail("VOLIA_RANGE_LIMIT", "Кількість повторень має бути цілим числом від 0 до 100000");
            std::string out;
            for (int i = 0; i < static_cast<int>(count_value); ++i) out += input;
            return string(out);
          }
          // Мітки типів — за еталоном volia.cpp type(): «null», не «нічого».
          if (name == "тип") {
            arity(1);
            const ValueRef& v = arguments[0];
            if (std::holds_alternative<std::monostate>(v->data)) return string("null");
            if (std::holds_alternative<double>(v->data)) return string("число");
             if (std::holds_alternative<volia::runtime::U32>(v->data)) return string("u32");
            if (std::holds_alternative<std::string>(v->data)) return string("текст");
            if (std::holds_alternative<bool>(v->data)) return string("логічне значення");
            if (std::holds_alternative<ArrayRef>(v->data)) return string("список");
            if (std::holds_alternative<DictRef>(v->data)) return string("словник");
            return string("функція");
          }
          // Q8 (рішення автора, 2026-10-30): повний Unicode (прості 1:1
          // відображення, таблиці volia_unicode.hpp) замість ASCII-підходу volia.cpp.
          // Вхід — текстова форма значення (як legacy text(args[0])).
          if (name == "верхній_регістр" || name == "нижній_регістр") {
            arity(1);
            const std::string text_form = display(arguments[0]);
            return string(name == "верхній_регістр" ? volia_unicode::uppercase(text_form) :
              volia_unicode::lowercase(text_form));
          }
          // Q3 (рішення автора, 2026-10-30): явне перетворення в логічне;
          // контракт truthy(): число ≠0 (скінченне), непорожній текст/список/
          // Dictionaries/booleans map to true; null maps to false. / Словник/логічне → істина; нічого → хиба.
          if (name == "логічне") { arity(1); return boolean(truthy(arguments[0])); }
          if (name == "друк") {
            for (std::size_t i = 0; i < arguments.size(); ++i) {
              if (i) std::cout << " ";
              std::cout << display(arguments[i]);
            }
            std::cout << '\n';
            return make();
          }
          // Файлові функції: контракти за volia.cpp:337–340 (шлях як текст,
          // read -> text, write/append -> true, file_exists -> boolean). / Прочитати → текст, записати/дописати → істина, файл_існує → логічне).
          if (name == "прочитати_файл" || name == "записати_файл" || name == "дописати_файл" ||
            name == "файл_існує") {
            const std::size_t expected =
              (name == "прочитати_файл" || name == "файл_існує") ? 1 : 2;
            if (arguments.size() != expected) fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name +
              "' очікує " + std::to_string(expected) + " аргумент(ів)");
            const std::string requested_path = display(arguments[0]);
            const std::filesystem::path path = std::filesystem::u8path(requested_path);
            if (name == "файл_існує") {
              std::error_code ec;
              const bool exists = std::filesystem::exists(path, ec);
              volia_last_fs_error = ec ? ec.message() : std::string();
              return boolean(exists && !ec);
            }
            if (name == "прочитати_файл") {
              std::ifstream file(path, std::ios::binary);
              if (!file) {
                volia_last_fs_error = "Не вдалося прочитати файл '" + requested_path + "'";
                fail("VOLIA_FILE_READ_FAILED", volia_last_fs_error);
              }
              std::ostringstream buffer;
              buffer << file.rdbuf();
              if (file.bad()) {
                volia_last_fs_error = "Помилка під час читання файлу '" + requested_path + "'";
                fail("VOLIA_FILE_READ_FAILED", volia_last_fs_error);
              }
              volia_last_fs_error.clear();
              return string(buffer.str());
            }
            const std::ios::openmode mode =
              name == "записати_файл"
                ? (std::ios::out | std::ios::binary | std::ios::trunc)
                : (std::ios::out | std::ios::binary | std::ios::app);
            std::ofstream file(path, mode);
            if (name == "записати_файл") {
              if (!file) {
                volia_last_fs_error = "Не вдалося записати файл '" + requested_path + "'";
                fail("VOLIA_FILE_WRITE_FAILED", volia_last_fs_error);
              }
              file << display(arguments[1]);
              file.close();
              if (!file) {
                volia_last_fs_error = "Помилка під час запису файлу '" + requested_path + "'";
                fail("VOLIA_FILE_WRITE_FAILED", volia_last_fs_error);
              }
              volia_last_fs_error.clear();
              return boolean(true);
            }
            if (!file) {
              volia_last_fs_error = "Не вдалося відкрити файл для дописування '" + requested_path + "'";
              fail("VOLIA_FILE_APPEND_FAILED", volia_last_fs_error);
            }
            file << display(arguments[1]);
            file.close();
            if (!file) {
              volia_last_fs_error = "Помилка під час дописування файлу '" + requested_path + "'";
              fail("VOLIA_FILE_APPEND_FAILED", volia_last_fs_error);
            }
            volia_last_fs_error.clear();
            return boolean(true);
          }
           if (name == "створити_папку") {
             arity(1);
             const std::string requested_path = display(arguments[0]);
             std::filesystem::path p(std::filesystem::u8path(requested_path));
             std::error_code ec;
             std::filesystem::create_directories(p, ec);
             const bool ok = !ec && std::filesystem::is_directory(p, ec) && !ec;
             if (!ok) volia_last_fs_error = "Не вдалося створити папку '" +
               requested_path + "': " + (ec ? ec.message() : "шлях не є папкою");
             else volia_last_fs_error.clear();
             return boolean(ok);
           }
           if (name == "видалити") {
             arity(1);
             std::filesystem::path p(std::filesystem::u8path(display(arguments[0])));
             std::error_code ec;
             std::filesystem::remove_all(p, ec);
              const bool ok = !ec;
             if (!ok) volia_last_fs_error = "Не вдалося видалити '" +
                display(arguments[0]) + "': " + ec.message();
             else volia_last_fs_error.clear();
             return boolean(ok);
           }
           if (name == "перейменувати") {
             arity(2);
             std::filesystem::path from(std::filesystem::u8path(display(arguments[0])));
             std::filesystem::path to(std::filesystem::u8path(display(arguments[1])));
             std::error_code ec;
             std::filesystem::rename(from, to, ec);
             const bool ok = ec.value() == 0;
             if (!ok) volia_last_fs_error = "Не вдалося перейменувати: " + ec.message();
             else volia_last_fs_error.clear();
             return boolean(ok);
           }
           if (name == "копіювати") {
             arity(2);
             std::filesystem::path from(std::filesystem::u8path(display(arguments[0])));
             std::filesystem::path to(std::filesystem::u8path(display(arguments[1])));
             std::error_code ec;
             std::filesystem::copy(from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
             const bool ok = ec.value() == 0;
             if (!ok) volia_last_fs_error = "Не вдалося скопіювати: " + ec.message();
             else volia_last_fs_error.clear();
             return boolean(ok);
           }
           if (name == "перемістити") {
             arity(2);
             std::filesystem::path from(std::filesystem::u8path(display(arguments[0])));
             std::filesystem::path to(std::filesystem::u8path(display(arguments[1])));
             std::error_code ec;
             std::filesystem::rename(from, to, ec);
             if (ec) { std::filesystem::copy(from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec); if (!ec) std::filesystem::remove_all(from, ec); }
             const bool ok = !ec || ec.value() == 0;
             if (!ok) volia_last_fs_error = "Не вдалося перемістити: " + ec.message();
             else volia_last_fs_error.clear();
             return boolean(ok);
           }
           if (name == "список_папки") {
             arity(1);
             const std::string requested_path = display(arguments[0]);
             std::filesystem::path p(std::filesystem::u8path(requested_path));
             auto values = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
             std::error_code ec;
             if (!std::filesystem::is_directory(p, ec) || ec) {
               volia_last_fs_error = "Не вдалося прочитати список папки '" +
                 requested_path + "': " + (ec ? ec.message() : "шлях не є папкою");
               return array(values);
             }
             std::filesystem::directory_iterator it(p, ec), end;
             while (!ec && it != end) {
               values->push_back(string(it->path().filename().u8string()));
               it.increment(ec);
             }
             if (ec) volia_last_fs_error = "Помилка читання списку папки '" +
               requested_path + "': " + ec.message();
             else volia_last_fs_error.clear();
             return array(values);
           }
           // Return the most recent filesystem operation error. / Повертає помилку останньої файлової операції.

            if (name == "помилка_файлу") {
              arity(0);
              return string(volia_last_fs_error);
            }
            if (name == "інформація_файлу") {
              arity(1);
              const std::string requested_path = display(arguments[0]);
              std::filesystem::path p(std::filesystem::u8path(requested_path));
              std::error_code ec;
              const bool exists = std::filesystem::exists(p, ec);
              bool isDir = false;
              std::uintmax_t size = 0;
              double stamp = 0;
            
              if (ec) {
                volia_last_fs_error = "Не вдалося отримати відомості про файл '" +
                  requested_path + "': " + ec.message();
              } else if (exists) {
                isDir = std::filesystem::is_directory(p, ec);
                if (ec) {
                  volia_last_fs_error = "Не вдалося визначити тип шляху '" +
                    requested_path + "': " + ec.message();
                } else {
                  if (!isDir) {
                    size = std::filesystem::file_size(p, ec);
                    if (ec) {
                      volia_last_fs_error = "Не вдалося отримати розмір '" +
                        requested_path + "': " + ec.message();
                      size = 0;
                    }
                  }
                  if (!ec) {
                    const auto modified = std::filesystem::last_write_time(p, ec);
                    if (!ec) {
                      stamp = static_cast<double>(modified.time_since_epoch().count());
                      volia_last_fs_error.clear();
                    } else {
                      volia_last_fs_error = "Не вдалося отримати час зміни '" +
                        requested_path + "': " + ec.message();
                    }
                  }
                }
              } else {
                // A missing path is a valid negative result, not an I/O failure.
                volia_last_fs_error.clear();
              }
            
              auto values = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
              values->push_back(boolean(exists));
              values->push_back(boolean(isDir));
              values->push_back(number(static_cast<double>(size)));
              values->push_back(number(stamp));
              return array(values);
            }
           if (name == "лексеми") {
             arity(1);
             const std::string& input = require_text(0);
             return string(volia_tokenize(input));
           }
#ifdef VOLIA_GUI_ENABLED
          // ==================== GUI ФУНКЦІЇ (модуль екран.*) ====================
           if (name == "екран.заголовок") {
             arity(2);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             std::string title = require_text(1);
             volia::gui::volia_gui_set_window_title((*win_ptr)->handle, title);
             return make();
           }
           if (name == "екран.ширина") {
             arity(1);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             return number(volia::gui::volia_gui_get_window_width((*win_ptr)->handle));
           }
           if (name == "екран.висота") {
             arity(1);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             return number(volia::gui::volia_gui_get_window_height((*win_ptr)->handle));
           }
          // Window / Вікно
          if (name == "екран.створити") {
            arity(3);
            double width = as_number(arguments[0]);
            double height = as_number(arguments[1]);
            std::string title = require_text(2);
            void* handle = volia::gui::volia_gui_create_window(width, height, title);
            if (!handle) fail("VOLIA_GUI_ERROR", "Не вдалося створити вікно");
            return window(make_runtime_shared<GuiWindow>(handle));
          }
          if (name == "екран.відкритий") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            return boolean(volia::gui::volia_gui_is_window_open((*win_ptr)->handle));
          }
          if (name == "екран.закрити") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            volia::gui::volia_gui_close_window((*win_ptr)->handle);
            return make();
          }
          if (name == "екран.оновити") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            volia::gui::volia_gui_poll_events((*win_ptr)->handle);
            return make();
          }
          if (name == "екран.очистити") {
            arity(4);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double r = as_number(arguments[1]);
            double g = as_number(arguments[2]);
            double b = as_number(arguments[3]);
            volia::gui::volia_gui_clear((*win_ptr)->handle, r, g, b);
            return make();
          }
          if (name == "екран.показати") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            volia::gui::volia_gui_present((*win_ptr)->handle);
            return make();
          }
          // Drawing / Малювання
          if (name == "екран.прямокутник") {
            arity(8);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double x = as_number(arguments[1]);
            double y = as_number(arguments[2]);
            double w = as_number(arguments[3]);
            double h = as_number(arguments[4]);
            double r = as_number(arguments[5]);
            double g = as_number(arguments[6]);
            double b = as_number(arguments[7]);
            volia::gui::volia_gui_draw_rectangle((*win_ptr)->handle, x, y, w, h, r, g, b);
            return make();
          }
          if (name == "екран.коло") {
            arity(7);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double x = as_number(arguments[1]);
            double y = as_number(arguments[2]);
            double radius = as_number(arguments[3]);
            double r = as_number(arguments[4]);
            double g = as_number(arguments[5]);
            double b = as_number(arguments[6]);
            volia::gui::volia_gui_draw_circle((*win_ptr)->handle, x, y, radius, r, g, b);
            return make();
          }
          if (name == "екран.лінія") {
            arity(8);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double x1 = as_number(arguments[1]);
            double y1 = as_number(arguments[2]);
            double x2 = as_number(arguments[3]);
            double y2 = as_number(arguments[4]);
            double r = as_number(arguments[5]);
            double g = as_number(arguments[6]);
            double b = as_number(arguments[7]);
            volia::gui::volia_gui_draw_line((*win_ptr)->handle, x1, y1, x2, y2, r, g, b);
            return make();
          }
          if (name == "екран.текст") {
            arity(8);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double x = as_number(arguments[1]);
            double y = as_number(arguments[2]);
            std::string text = require_text(3);
            double r = as_number(arguments[4]);
            double g = as_number(arguments[5]);
            double b = as_number(arguments[6]);
            double fontSize = as_number(arguments[7]);
            volia::gui::volia_gui_draw_text((*win_ptr)->handle, x, y, text, r, g, b, fontSize);
            return make();
          }
          // Events / Події
          if (name == "екран.клавіша_натиснута") {
            arity(2);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double keyCode = as_number(arguments[1]);
            return boolean(volia::gui::volia_gui_is_key_pressed((*win_ptr)->handle, keyCode));
          }
          if (name == "екран.клавіша_затиснута") {
            arity(2);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double keyCode = as_number(arguments[1]);
            return boolean(volia::gui::volia_gui_is_key_down((*win_ptr)->handle, keyCode));
          }
          if (name == "екран.миша_х") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            return number(volia::gui::volia_gui_get_mouse_x((*win_ptr)->handle));
          }
          if (name == "екран.миша_у") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            return number(volia::gui::volia_gui_get_mouse_y((*win_ptr)->handle));
          }
          if (name == "екран.миша_натиснута") {
            arity(2);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double buttonCode = as_number(arguments[1]);
            return boolean(volia::gui::volia_gui_is_mouse_button_pressed((*win_ptr)->handle, buttonCode));
          }
          if (name == "екран.миша_затиснута") {
            arity(2);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double buttonCode = as_number(arguments[1]);
            return boolean(volia::gui::volia_gui_is_mouse_button_down((*win_ptr)->handle, buttonCode));
          }
          // Widgets / Віджети
          if (name == "екран.кнопка") {
            arity(6);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double x = as_number(arguments[1]);
            double y = as_number(arguments[2]);
            double w = as_number(arguments[3]);
            double h = as_number(arguments[4]);
            std::string text = require_text(5);
            return boolean(volia::gui::volia_gui_button((*win_ptr)->handle, x, y, w, h, text));
          }
           if (name == "екран.взяти_текст") {
             arity(1);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             return string(volia::gui::volia_gui_take_typed_text((*win_ptr)->handle));
           }
          if (name == "екран.композиція") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            return string(volia::gui::volia_gui_get_composition_text((*win_ptr)->handle));
          }

          // Utilities / Утиліти
           if (name == "екран.прочитати_буфер") {
             arity(1);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             return string(volia::gui::volia_gui_read_clipboard((*win_ptr)->handle));
           }
          if (name == "екран.записати_буфер") {
            arity(2);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            std::string text = require_text(1);
            return boolean(volia::gui::volia_gui_write_clipboard((*win_ptr)->handle, text));
          }
          if (name == "екран.прокрутка_поля") {
            if (arguments.size() != 5 && arguments.size() != 6) {
              fail("VOLIA_ARGUMENT_COUNT", "Функція 'екран.прокрутка_поля' очікує 5 або 6 аргумент(ів)");
            }
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            double fx = as_number(arguments[1]);
            double fy = as_number(arguments[2]);
            double fw = as_number(arguments[3]);
            double fh = as_number(arguments[4]);
            int axis = 0;
            if (arguments.size() == 6) axis = (int)as_number(arguments[5]);
            if (axis == 1) {
              return number(volia::gui::volia_gui_get_field_scroll_col((*win_ptr)->handle, fx, fy, fw, fh));
            }
            return number(volia::gui::volia_gui_get_field_scroll((*win_ptr)->handle, fx, fy, fw, fh));
          }
if (name == "екран.відкрити_файл") {
             arity(3);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             std::string title = require_text(1);
             std::string filter = require_text(2);
             return string(volia::gui::volia_gui_open_file_dialog((*win_ptr)->handle, title, filter));
           }
           if (name == "екран.зберегти_файл") {
             arity(3);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             std::string title = require_text(1);
             std::string filter = require_text(2);
             return string(volia::gui::volia_gui_save_file_dialog((*win_ptr)->handle, title, filter));
           }
           if (name == "екран.вибрати_папку") {
             arity(2);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             std::string title = require_text(1);
             return string(volia::gui::volia_gui_choose_folder_dialog((*win_ptr)->handle, title));
           }
                     if (name == "екран.прапорець") {
             arity(5);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             double x = as_number(arguments[1]);
             double y = as_number(arguments[2]);
             std::string label = require_text(3);
             bool checked = as_number(arguments[4]) != 0.0;
             return boolean(volia::gui::volia_gui_checkbox((*win_ptr)->handle, x, y, label, checked));
            }
            if (name == "екран.список") {
              arity(7);
              auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
              if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
              double x = as_number(arguments[1]);
              double y = as_number(arguments[2]);
              double w = as_number(arguments[3]);
              double h = as_number(arguments[4]);
              std::string items = require_text(5);
              double selected = as_number(arguments[6]);
              return number(volia::gui::volia_gui_list((*win_ptr)->handle, x, y, w, h, items, selected));
            }
            if (name == "екран.ползунок") {
              arity(8);
              auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
              if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
              double x = as_number(arguments[1]);
              double y = as_number(arguments[2]);
              double w = as_number(arguments[3]);
              double h = as_number(arguments[4]);
              double value = as_number(arguments[5]);
              double mn = as_number(arguments[6]);
              double mxv = as_number(arguments[7]);
              return number(volia::gui::volia_gui_slider((*win_ptr)->handle, x, y, w, h, value, mn, mxv));
           }
           if (name == "екран.вкладки") {
             arity(7);
             auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
             if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
             double x = as_number(arguments[1]);
             double y = as_number(arguments[2]);
             double w = as_number(arguments[3]);
             double h = as_number(arguments[4]);
             double active = as_number(arguments[5]);
             std::string items = require_text(6);
             return number(volia::gui::volia_gui_tabs((*win_ptr)->handle, x, y, w, h, active, items));
            }
           if (name == "екран.fps") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            return number(volia::gui::volia_gui_get_fps((*win_ptr)->handle));
          }
          if (name == "екран.час") {
            arity(1);
            auto win_ptr = std::get_if<WindowRef>(&arguments[0]->data);
            if (!win_ptr) fail("VOLIA_TYPE_ERROR", "Очікується вікно");
            return number(volia::gui::volia_gui_get_time((*win_ptr)->handle));
          }

          // Desktop interaction: each state-changing operation requires an OS confirmation. / Взаємодія з робочим столом: кожна операція зміни стану потребує підтвердження ОС.
          if (name == "екран.робочий_стіл.активне_вікно") { arity(0); return string(volia::gui::volia_gui_desktop_active_window_title()); }
          if (name == "екран.робочий_стіл.елементи") { arity(0); return string(volia::gui::volia_gui_desktop_native_controls()); }
          if (name == "екран.робочий_стіл.ширина") { arity(0); return number(volia::gui::volia_gui_desktop_screen_width()); }
          if (name == "екран.робочий_стіл.висота") { arity(0); return number(volia::gui::volia_gui_desktop_screen_height()); }
          if (name == "екран.робочий_стіл.курсор_х") { arity(0); return number(volia::gui::volia_gui_desktop_cursor_x()); }
          if (name == "екран.робочий_стіл.курсор_у") { arity(0); return number(volia::gui::volia_gui_desktop_cursor_y()); }
          if (name == "екран.робочий_стіл.знімок") { arity(1); return boolean(volia::gui::volia_gui_desktop_capture_screen(require_text(0))); }
          if (name == "екран.робочий_стіл.клацнути") { arity(3); return boolean(volia::gui::volia_gui_desktop_click(as_number(arguments[0]),as_number(arguments[1]),require_text(2))); }
          if (name == "екран.робочий_стіл.ввести_текст") { arity(2); return boolean(volia::gui::volia_gui_desktop_type_text(require_text(0),require_text(1))); }
          if (name == "екран.робочий_стіл.клавіша") { arity(1); return boolean(volia::gui::volia_gui_desktop_press_key(require_text(0))); }
          if (name == "екран.робочий_стіл.прокрутити") { arity(2); return boolean(volia::gui::volia_gui_desktop_scroll(require_text(0),as_number(arguments[1]))); }
          if (name == "екран.робочий_стіл.очікувати") { arity(1); return boolean(volia::gui::volia_gui_desktop_wait(as_number(arguments[0]))); }
#endif
#ifdef VOLIA_AI_ENABLED
            // Tensor built-ins / Вбудовані функції тензорів
            if (name == "тензор.створити") {
                arity(2);
                std::size_t rows = static_cast<std::size_t>(as_number(arguments[0]));
                std::size_t cols = static_cast<std::size_t>(as_number(arguments[1]));
                return tensor(tensor_make(rows, cols));
            }
            if (name == "тензор.заповнити") {
                arity(2);
                auto t = std::get_if<TensorRef>(&arguments[0]->data);
                if (!t) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                double v = as_number(arguments[1]);
                return tensor(tensor_fill(*t, v));
            }
            if (name == "тензор.встановити") {
                arity(4);
                auto t = std::get_if<TensorRef>(&arguments[0]->data);
                if (!t) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                std::size_t r = static_cast<std::size_t>(as_number(arguments[1]));
                std::size_t c = static_cast<std::size_t>(as_number(arguments[2]));
                double v = as_number(arguments[3]);
                tensor_set(*t, r, c, v);
                return make();
            }
            if (name == "тензор.отримати") {
                arity(3);
                auto t = std::get_if<TensorRef>(&arguments[0]->data);
                if (!t) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                std::size_t r = static_cast<std::size_t>(as_number(arguments[1]));
                std::size_t c = static_cast<std::size_t>(as_number(arguments[2]));
                double v = tensor_get(*t, r, c);
                return number(v);
            }
            if (name == "тензор.додати") {
                arity(2);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                auto b = std::get_if<TensorRef>(&arguments[1]->data);
                if (!a || !b) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                return tensor(tensor_add(*a, *b));
            }
            if (name == "тензор.множити") {
                arity(2);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                auto b = std::get_if<TensorRef>(&arguments[1]->data);
                if (!a || !b) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                return tensor(tensor_mul(*a, *b));
            }
            if (name == "тензор.матмул") {
                arity(2);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                auto b = std::get_if<TensorRef>(&arguments[1]->data);
                if (!a || !b) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                return tensor(tensor_matmul(*a, *b));
            }
            if (name == "тензор.сигмойд") {
                arity(1);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                if (!a) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                return tensor(tensor_sigmoid(*a));
            }
            if (name == "тензор.масштаб") {
                arity(2);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                if (!a) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                double factor = as_number(arguments[1]);
                auto r = tensor_make((*a)->rows, (*a)->cols);
                for (std::size_t i=0;i<(*a)->rows;++i)
                    for (std::size_t j=0;j<(*a)->cols;++j)
                        r->data[i][j]=(*a)->data[i][j]*factor;
                return tensor(r);
            }
            if (name == "тензор.транспонувати") {
                arity(1);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                if (!a) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                auto r = tensor_make((*a)->cols, (*a)->rows);
                for (std::size_t i=0;i<(*a)->rows;++i)
                    for (std::size_t j=0;j<(*a)->cols;++j)
                        r->data[j][i]=(*a)->data[i][j];
                return tensor(r);
            }
            if (name == "тензор.сума") {
                arity(1);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                if (!a) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                double sum=0;
                for (std::size_t i=0;i<(*a)->rows;++i)
                    for (std::size_t j=0;j<(*a)->cols;++j)
                        sum += (*a)->data[i][j];
                return number(sum);
            }
            if (name == "тензор.випадковий") {
                arity(3);
                auto a = std::get_if<TensorRef>(&arguments[0]->data);
                if (!a) fail("VOLIA_TYPE_ERROR", "Очікується тензор");
                double lo = as_number(arguments[1]);
                double hi = as_number(arguments[2]);
                std::mt19937 rng(12345);
                std::uniform_real_distribution<double> dist(lo, hi);
                for (std::size_t i=0;i<(*a)->rows;++i)
                    for (std::size_t j=0;j<(*a)->cols;++j)
                        (*a)->data[i][j] = dist(rng);
                return make();
            }

            if (name == "gpu.доступний") {
                arity(0);
                return boolean(volia_ai_gpu::available());
            }
            if (name == "gpu.backend") {
                arity(0);
                return string(volia_ai_gpu::available() ? "cuda" : "cpu");
            }
            if (name == "gpu.буфер_створити") {
                arity_range(1, 3);
                double requested = as_number(arguments[0]);
                if (!std::isfinite(requested) || requested < 1.0 ||
                    requested != std::floor(requested) || requested > 67108864.0)
                    fail("VOLIA_GPU_BUFFER_SIZE", "Кількість елементів GPU-буфера має бути цілим числом від 1 до 67108864");
                std::string element_type = "float64";
                GpuBufferRef shared_with;
                if (arguments.size() >= 2) {
                    if (auto type = std::get_if<std::string>(&arguments[1]->data)) element_type = *type;
                    else if (auto source = std::get_if<GpuBufferRef>(&arguments[1]->data)) {
                        if (!*source || arguments.size() == 3) fail("VOLIA_TYPE_ERROR", "Другий аргумент має бути типом або GPU-буфером; третій аргумент дозволений лише після типу");
                        shared_with = *source;
                    } else fail("VOLIA_TYPE_ERROR", "Другий аргумент має бути назвою типу або GPU-буфером");
                }
                if (arguments.size() == 3) {
                    auto source = std::get_if<GpuBufferRef>(&arguments[2]->data);
                    if (!source || !*source) fail("VOLIA_TYPE_ERROR", "Третій аргумент має бути GPU-буфером для спільного CUDA-контексту");
                    shared_with = *source;
                }
                const std::size_t element_size = volia_ai_gpu::data_type_size(element_type);
                if (element_size == 0) fail("VOLIA_GPU_BUFFER_TYPE", "Непідтримуваний тип GPU-буфера: " + element_type);
                auto buffer = volia_ai_gpu::create_buffer(static_cast<std::size_t>(requested) * element_size, shared_with, element_type);
                if (!buffer) fail("VOLIA_GPU_UNAVAILABLE", "Не вдалося створити CUDA-буфер; перевірте драйвер і доступність GPU");
                return gpu_buffer(std::move(buffer));
            }
            if (name == "gpu.буфер_записати") {
                arity(2);
                auto buffer = std::get_if<GpuBufferRef>(&arguments[0]->data);
                auto values = std::get_if<ArrayRef>(&arguments[1]->data);
                if (!buffer || !*buffer || !values || !*values)
                    fail("VOLIA_TYPE_ERROR", "Очікується GPU-буфер і список чисел");
                std::vector<double> host;
                host.reserve((*values)->size());
                for (const auto& item : **values) host.push_back(as_number(item));
                if (!volia_ai_gpu::upload_buffer(*buffer, host))
                    fail("VOLIA_GPU_TRANSFER", "Не вдалося передати дані з CPU до GPU або буфер замалий");
                return boolean(true);
            }
            if (name == "gpu.буфер_прочитати") {
                arity(2);
                auto buffer = std::get_if<GpuBufferRef>(&arguments[0]->data);
                if (!buffer || !*buffer) fail("VOLIA_TYPE_ERROR", "Очікується GPU-буфер");
                double requested = as_number(arguments[1]);
                if (!std::isfinite(requested) || requested < 0.0 ||
                    requested != std::floor(requested) || requested > 67108864.0)
                    fail("VOLIA_GPU_BUFFER_SIZE", "Кількість елементів для читання має бути цілим невід'ємним числом");
                std::vector<double> host;
                if (!volia_ai_gpu::download_buffer(*buffer, static_cast<std::size_t>(requested), host))
                    fail("VOLIA_GPU_TRANSFER", "Не вдалося прочитати дані GPU або запитаний обсяг перевищує буфер");
                auto result = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
                result->reserve(host.size());
                for (double value : host) result->push_back(number(value));
                return array(result);
            }
            if (name == "gpu.буфер_місткість") {
                arity(1);
                auto buffer = std::get_if<GpuBufferRef>(&arguments[0]->data);
                if (!buffer || !*buffer) fail("VOLIA_TYPE_ERROR", "Очікується GPU-буфер");
                return number(static_cast<double>((*buffer)->bytes / (*buffer)->element_size));
            }
            if (name == "gpu.ядро_запустити") {
                arity(5);
                auto ptx = std::get_if<std::string>(&arguments[0]->data);
                auto entry = std::get_if<std::string>(&arguments[1]->data);
                auto values = std::get_if<ArrayRef>(&arguments[2]->data);
                auto grid_values = std::get_if<ArrayRef>(&arguments[3]->data);
                auto block_values = std::get_if<ArrayRef>(&arguments[4]->data);
                if (!ptx || !entry || !values || !*values || !grid_values || !*grid_values || !block_values || !*block_values)
                    fail("VOLIA_TYPE_ERROR", "Очікуються PTX-текст, ім'я ядра та списки аргументів, grid і block");
                std::vector<volia_ai_gpu::KernelArgument> kernel_arguments;
                kernel_arguments.reserve((*values)->size());
                for (const auto& item : **values) {
                    if (auto buffer = std::get_if<GpuBufferRef>(&item->data)) {
                        if (!*buffer) fail("VOLIA_GPU_ARGUMENT", "Передано порожній GPU-буфер");
                        kernel_arguments.push_back(volia_ai_gpu::KernelArgument::from_buffer(*buffer));
                    } else if (auto scalar = std::get_if<double>(&item->data)) {
                        kernel_arguments.push_back(volia_ai_gpu::KernelArgument::from_number(*scalar));
                    } else if (auto descriptor = std::get_if<DictRef>(&item->data)) {
                        if (!*descriptor) fail("VOLIA_GPU_ARGUMENT", "Порожній опис типізованого аргументу GPU-ядра");
                        auto type_it = (*descriptor)->find("тип");
                        if (type_it == (*descriptor)->end()) type_it = (*descriptor)->find("тип_аргументу");
                        auto value_it = (*descriptor)->find("значення");
                        if (type_it == (*descriptor)->end() || value_it == (*descriptor)->end())
                            fail("VOLIA_GPU_ARGUMENT", "Типізований аргумент має містити поля тип і значення");
                        auto type = std::get_if<std::string>(&type_it->second->data);
                        if (!type) fail("VOLIA_GPU_ARGUMENT", "Тип типізованого аргументу має бути текстом");
                        double scalar_value = 0.0;
                        if (auto numeric = std::get_if<double>(&value_it->second->data)) scalar_value = *numeric;
                        else if (*type == "bool") {
                            auto boolean_value = std::get_if<bool>(&value_it->second->data);
                            if (!boolean_value) fail("VOLIA_GPU_ARGUMENT", "Значення bool має бути логічним або числом 0/1");
                            scalar_value = *boolean_value ? 1.0 : 0.0;
                        } else fail("VOLIA_GPU_ARGUMENT", "Значення типізованого аргументу має бути числом");
                        try { kernel_arguments.push_back(volia_ai_gpu::KernelArgument::from_typed_number(*type, scalar_value)); }
                        catch (const std::exception& error) { fail("VOLIA_GPU_ARGUMENT_TYPE", error.what()); }
                    } else {
                        fail("VOLIA_GPU_ARGUMENT", "Аргумент ядра має бути GPU-буфером, числом FP64 або описом типізованого скаляра");
                    }
                }
                auto dimensions = [&](const ArrayRef& source, const char* label) {
                    std::vector<std::uint32_t> result;
                    if (!source || (*source)->empty() || (*source)->size() > 3)
                        fail("VOLIA_GPU_LAUNCH_DIMENSIONS", std::string("Некоректні розмірності ") + label);
                    result.reserve((*source)->size());
                    for (const auto& item : **source) {
                        double value = as_number(item);
                        if (!std::isfinite(value) || value < 1.0 || value > 65535.0 || value != std::floor(value))
                            fail("VOLIA_GPU_LAUNCH_DIMENSIONS", std::string("Розмірність ") + label + " має бути цілим числом від 1 до 65535");
                        result.push_back(static_cast<std::uint32_t>(value));
                    }
                    return result;
                };
                auto grid = dimensions(*grid_values, "grid");
                auto block = dimensions(*block_values, "block");
                if (!volia_ai_gpu::launch_ptx(*ptx, *entry, kernel_arguments, grid, block))
                    fail("VOLIA_GPU_KERNEL_LAUNCH", "Не вдалося завантажити або виконати PTX-ядро; перевірте PTX, аргументи, контекст і межі запуску");
                return boolean(true);
            }
            if (name == "gpu.синхронізувати") {
                arity(1);
                auto buffer = std::get_if<GpuBufferRef>(&arguments[0]->data);
                if (!buffer || !*buffer) fail("VOLIA_TYPE_ERROR", "Очікується GPU-буфер");
                if (!volia_ai_gpu::synchronize_buffer(*buffer))
                    fail("VOLIA_GPU_SYNCHRONIZATION", "Не вдалося синхронізувати CUDA-контекст");
                return boolean(true);
            }
#endif // VOLIA_AI_ENABLED
        }
        if (functions.find(name) == functions.end() && (name == "містить_ключ" || name ==
          "значення_або" || name == "ключі" || name == "значення" || name == "видалити_ключ")) {
          const std::size_t expected = (name == "ключі" || name == "значення") ? 1 : ((name ==
            "містить_ключ" || name == "видалити_ключ") ? 2 : 3);
          if (arguments.size() != expected) fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name +
            "' очікує " + std::to_string(expected) + " аргумент(ів)");
          auto dict = std::get_if<DictRef>(&arguments[0]->data);
          if (!dict) fail("VOLIA_TYPE_ERROR", "Функція '" + name +
            "' очікує словник першим аргументом");
          std::string key;
          if (name != "ключі" && name != "значення") {
            auto key_value = std::get_if<std::string>(&arguments[1]->data);
            if (!key_value) fail("VOLIA_DICT_KEY_TYPE", "Ключ словника має бути текстом");
            key = *key_value;
          }
          if (name == "містить_ключ") return boolean((*dict)->find(key) != (*dict)->end());
          if (name == "значення_або") { auto it = (*dict)->find(key); return it == (*dict)->end() ?
            arguments[2] : it->second; }
          if (name == "ключі") {
            auto result = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
            for (const auto& kv : **dict) result->push_back(string(kv.first));
            return array(result);
          }
          if (name == "значення") {
            auto result = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
            for (const auto& kv : **dict) result->push_back(kv.second);
            return array(result);
          }
          auto it = (*dict)->find(key); if (it == (*dict)->end()) fail("VOLIA_KEY_NOT_FOUND",
            "Ключ словника не знайдено: " + key); (*dict)->erase(it); return make();
        }
        if ((name == "довжина" || name == "розмір" || name == "length" || name == "len") &&
          functions.find(name) == functions.end()) {
          if (arguments.size() != 1) fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name +
            "' очікує 1 аргумент(ів)");
          auto v = arguments[0];
          if (auto text_value = std::get_if<std::string>(&v->data)) {
            std::size_t codepoints = 0;
            for (unsigned char byte : *text_value) if ((byte & 0xC0) != 0x80) ++codepoints;
            return number(static_cast<double>(codepoints));
          }
          if (auto list_value = std::get_if<ArrayRef>(&v->data)) return
            number(static_cast<double>((*list_value)->size()));
          if (auto dict_value = std::get_if<DictRef>(&v->data)) return
            number(static_cast<double>((*dict_value)->size()));
          fail("VOLIA_TYPE_ERROR", "Функція '" + name +
            "' підтримує лише текст, список або словник");
        }
        if ((name == "діапазон" || name == "range") && functions.find(name) == functions.end()) {
          if (arguments.empty() || arguments.size() > 3)
            fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name + "' очікує 1, 2 або 3 аргументи");
          double start = arguments.size() == 1 ? 0.0 : as_number(arguments[0]);
          double finish = arguments.size() == 1 ? as_number(arguments[0]) : as_number(arguments[1]);
          double step = arguments.size() == 3 ? as_number(arguments[2]) : 1.0;
          if (!std::isfinite(start) || !std::isfinite(finish) || !std::isfinite(step))
            fail("VOLIA_RANGE_LIMIT", "Межі та крок діапазону мають бути скінченними числами");
          if (step == 0.0) fail("VOLIA_VALUE_ERROR", "Крок діапазону не може дорівнювати нулю");
          auto values = make_runtime_shared<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(runtime_context));
          for (double i = start; step > 0.0 ? i < finish : i > finish; i += step) {
            if (values->size() >= MAX_COLLECTION_ITEMS)
              fail("VOLIA_RANGE_LIMIT", "Діапазон перевищує ліміт у 100000 елементів");
            values->push_back(number(i));
          }
          return array(values);
        }
        auto f = functions.find(name);
        if (f != functions.end()) {
          Node* fn = f->second;
          if (fn->elements.size() != arguments.size())
            fail("VOLIA_ARGUMENT_COUNT", "Функція '" + name + "' очікує " +
              std::to_string(fn->elements.size()) + " аргумент(ів)");
          if (call_depth >= MAX_CALL_DEPTH)
            fail("VOLIA_CALL_DEPTH_LIMIT", "Перевищено ліміт вкладеності викликів функцій (256)");
          CallDepthGuard depth_guard(call_depth);
          ScopeGuard scope_guard(scopes);
          for (size_t i = 0; i < fn->elements.size(); ++i) {
            std::string declared = unquote(field(fn->elements[i], "declaredType"));
            if (declared != "null" && !declared.empty()) {
              declared = normalize_type(declared);
              if (declared.rfind("invalid:", 0) == 0) fail("VOLIA_UNKNOWN_TYPE",
                "Невідомий тип параметра: " + declared.substr(8));
              if (declared == "void") fail("VOLIA_VOID_PARAMETER_TYPE",
                "Параметр не може мати тип «нічого»");
              if (!matches_type(arguments[i], declared)) fail("VOLIA_TYPE_MISMATCH", "Параметр '" +
                unquote(field(fn->elements[i], "name")) + "' має несумісний тип '" +
                  value_type(arguments[i]) + "'");
            } else declared.clear();
            scopes.back()[unquote(field(fn->elements[i], "name"))] = Binding{arguments[i],
              declared};
          }
          ValueRef result = make();
          Node* body = child(fn, "body");
          try {
            if (body && body->type == "Block") {
              for (Node* statement : body->statements) execute(statement);
            } else execute(body);
          } catch (const ReturnSignal& r) { result = r.value; }
          std::string return_type = unquote(field(fn, "declaredReturnType"));
          if (return_type != "null" && !return_type.empty()) {
            return_type = normalize_type(return_type);
            if (return_type.rfind("invalid:", 0) == 0) fail("VOLIA_UNKNOWN_TYPE",
              "Невідомий тип результату функції: " + return_type.substr(8));
            if (!matches_type(result, return_type)) fail("VOLIA_RETURN_TYPE_MISMATCH", "Функція '" +
              name + "' повернула значення типу '" + value_type(result) +
                "', що не відповідає оголошеному типу '" + return_type + "'");
          }
          return result;
        }
      }
      fail("VOLIA_UNKNOWN_FUNCTION", "Функцію '" + (callee && callee->type == "Identifier" ?
        unquote(field(callee, "name")) : std::string("<вираз>")) + "' не оголошено");
    }
    fail("VOLIA_UNSUPPORTED_EXPRESSION", "Непідтримуваний вираз AST: " + n->type);
  }
  std::filesystem::path resolve_module_path(const std::string& requested) {
    if (requested.empty()) fail("VOLIA_IMPORT_PATH_EMPTY", "Шлях імпорту не може бути порожнім");
    std::filesystem::path rel(std::filesystem::u8path(requested));
    if (rel.extension().empty()) rel += ".volia";
    if (rel.extension() != ".volia")
      fail("VOLIA_IMPORT_EXTENSION", "Модулі Volia мають розширення .volia");

    std::vector<std::filesystem::path> candidates;
    if (rel.is_absolute()) candidates.push_back(rel);
    else {
      if (!current_source_path.empty()) candidates.push_back(current_source_path.parent_path() /
        rel);
      std::error_code cwd_ec;
      auto cwd = std::filesystem::current_path(cwd_ec);
      if (!cwd_ec) candidates.push_back(cwd / rel);
    }
    std::error_code ec;
    for (const auto& candidate : candidates) {
      ec.clear();
      if (std::filesystem::is_regular_file(candidate, ec) && !ec) {
        auto canonical = std::filesystem::weakly_canonical(candidate, ec);
        if (!ec) return canonical;
        return std::filesystem::absolute(candidate, ec).lexically_normal();
      }
    }
    fail("VOLIA_IMPORT_NOT_FOUND", "Не знайдено модуль '" + requested +
      "' (очікується файл .volia)");
  }

  void execute_import(Node* n) {
    current_node = n;
    const std::string requested = decode_string_literal(unquote(field(n, "path")));
    const auto path = resolve_module_path(requested);
    const std::string key = path.generic_string();
    auto found = module_cache.find(key);
    if (found != module_cache.end()) {
      if (found->second == 2) return;
      if (found->second == 1) {
        std::ostringstream chain;
        auto first = std::find(module_load_stack.begin(), module_load_stack.end(), key);
        if (first == module_load_stack.end()) first = module_load_stack.begin();
        bool separator = false;
        for (auto it = first; it != module_load_stack.end(); ++it) {
          if (separator) chain << " -> ";
          chain << *it;
          separator = true;
        }
        if (separator) chain << " -> ";
        chain << key;
        fail("VOLIA_IMPORT_CYCLE", "Виявлено циклічний імпорт: " + chain.str());
      }
    }
    if (module_count >= MAX_MODULES)
      fail("VOLIA_IMPORT_LIMIT", "Перевищено ліміт модулів (256)");

    std::error_code size_ec;
    const auto source_size = std::filesystem::file_size(path, size_ec);
    if (size_ec) fail("VOLIA_SOURCE_READ_FAILED", "Не вдалося отримати розмір модуля '" +
      path.string() + "'");
    if (source_size > MAX_SOURCE_BYTES) fail("VOLIA_SOURCE_SIZE_LIMIT",
      "Розмір модуля перевищує 16 MiB: " + path.string());
    std::ifstream input(path, std::ios::binary);
    if (!input) fail("VOLIA_SOURCE_READ_FAILED", "Не вдалося прочитати модуль '" + path.string() +
      "'");
    std::string source((std::istreambuf_iterator<char>(input)), {});
    if (input.bad()) fail("VOLIA_SOURCE_READ_FAILED", "Помилка читання модуля '" + path.string() +
      "'");
    module_cache[key] = 1;
    ++module_count;
    module_load_stack.push_back(key);
    const auto previous_path = current_source_path;
    Node* previous_node = current_node;
    try {
      auto tokens = indentation_syntax ? lex_indent_tokens(source) : Lexer(source).run();
      Parser parser(std::move(tokens), indentation_syntax);
      Node* module_ast = parser.run();
      module_ast_owners.push_back(parser.ownership());
      current_source_path = path;
      execute(module_ast);
      current_source_path = previous_path;
      current_node = previous_node;
      module_cache[key] = 2;
      module_load_stack.pop_back();
    } catch (...) {
      current_source_path = previous_path;
      current_node = previous_node;
      module_cache.erase(key);
      --module_count;
      if (!module_load_stack.empty() && module_load_stack.back() == key)
        module_load_stack.pop_back();
      throw;
    }
  }

  void execute(Node* n) {
    if (!n) return;
    tick(n);
    if (n->type == "Program") {
      // Register every class before executing top-level statements so that / Реєструй усі класи до виконання інструкцій верхнього рівня, щоб
      // construction does not depend on declaration order. / створення об'єктів не залежало від порядку оголошень.
      for (Node* statement : n->statements) {
        if (statement && statement->type == "Class")
          classes[unquote(field(statement, "name"))] = statement;
      }
      for (Node* statement : n->statements) execute(statement);
      return;
    }
    if (n->type == "Block") {
      ScopeGuard scope_guard(scopes);
      for (Node* s : n->statements) execute(s);
      return;
    }
    if (n->type == "Class") {
      const std::string name = unquote(field(n, "name"));
      classes[name] = n;
      return;
    }
    if (n->type == "Function") {
      for (Node* param : n->elements) {
        std::string declared_param = unquote(field(param, "declaredType"));
        if (declared_param != "null" && !declared_param.empty()) {
          declared_param = normalize_type(declared_param);
          if (declared_param.rfind("invalid:", 0) == 0) fail("VOLIA_UNKNOWN_TYPE",
            "Невідомий тип параметра: " + declared_param.substr(8));
          if (declared_param == "void") fail("VOLIA_VOID_PARAMETER_TYPE",
            "Параметр не може мати тип «нічого»");
        }
      }
      std::string declared_fn_return = unquote(field(n, "declaredReturnType"));
      if (declared_fn_return != "null" && !declared_fn_return.empty()) {
        declared_fn_return = normalize_type(declared_fn_return);
        if (declared_fn_return.rfind("invalid:", 0) == 0) fail("VOLIA_UNKNOWN_TYPE",
          "Невідомий тип результату функції: " + declared_fn_return.substr(8));
      }
      functions[unquote(field(n, "name"))] = n; return;
    }
    if (n->type == "Let") {
      const std::string name = unquote(field(n, "name"));
      if (scopes.back().count(name))
        fail("VOLIA_DUPLICATE_VARIABLE", "Змінну '" + name + "' уже оголошено в цій області");
      ValueRef value = eval(child(n, "value"));
      std::string declared = unquote(field(n, "declaredType"));
      if (declared != "null" && !declared.empty()) {
        declared = normalize_type(declared);
        if (declared.rfind("invalid:", 0) == 0) fail("VOLIA_UNKNOWN_TYPE", "Невідомий тип змінної: "
          + declared.substr(8));
        if (declared == "void") fail("VOLIA_TYPE_MISMATCH", "Змінна не може мати тип 'нічого'");
        if (!matches_type(value, declared)) fail("VOLIA_TYPE_MISMATCH", "Змінна '" + name +
          "' отримує значення типу '" + value_type(value) + "', несумісне з типом '" + declared +
            "'");
      } else declared.clear();
      scopes.back()[name] = Binding{value, declared}; return;
    }
    if (n->type == "Assign") {
      Node* target = child(n, "target");
      if (!target || (target->type != "Identifier" && target->type != "Index" &&
          target->type != "Member"))
        fail("VOLIA_INVALID_ASSIGNMENT_TARGET",
          "Ціль присвоювання має бути змінною, полем об'єкта або елементом колекції");
      auto value = eval(child(n, "value"));
      current_node = n;
      auto op = unquote(field(n, "operator"));
      ValueRef old;
      ValueRef container_value;
      ValueRef index_value;
      ObjectRef object_value;
      std::string object_field_name;
      std::string name;
      std::size_t resolved_index = 0;
      if (target->type == "Identifier") { name = unquote(field(target, "name")); if (op != "=") old
        = lookup(name); }
      else if (target->type == "Member") {
        ValueRef receiver = eval(child(target, "object"));
        auto instance = std::get_if<ObjectRef>(&receiver->data);
        if (!instance || !*instance)
          fail("VOLIA_MEMBER_ASSIGNMENT_TYPE", "Присвоювати можна лише полю об'єкта класу");
        object_value = *instance;
        object_field_name = unquote(field(target, "name"));
        auto field_it = object_value->fields.find(object_field_name);
        if (field_it == object_value->fields.end())
          fail("VOLIA_UNKNOWN_OBJECT_FIELD", "Об'єкт класу '" + object_value->class_name +
            "' не має поля '" + object_field_name + "'");
        if (op != "=") old = field_it->second;
      }
      else {
        container_value = eval(child(target, "value")); index_value = eval(child(target, "index"));
        // Q2 (2026-10-30): негативний індекс — від кінця (еталон volia.cpp:512).
        if (auto a = std::get_if<ArrayRef>(&container_value->data)) {
          double ixn = as_number(index_value);
          if (!std::isfinite(ixn) || std::floor(ixn) != ixn) fail("VOLIA_INVALID_INDEX",
            "Індекс має бути цілим числом");
          const double n = static_cast<double>((*a)->size());
          const double adjusted = ixn < 0.0 ? ixn + n : ixn;
          if (adjusted < 0.0 || adjusted >= n) fail("VOLIA_INDEX_OUT_OF_RANGE",
            "Індекс списку поза межами");
          resolved_index = static_cast<std::size_t>(adjusted);
          old = (*a)->at(resolved_index);
        }
        else if (auto d = std::get_if<DictRef>(&container_value->data)) {
          auto key = std::get_if<std::string>(&index_value->data);
          if (!key) fail("VOLIA_DICT_KEY_TYPE", "Ключ словника має бути текстом");
          auto it = (*d)->find(*key);
          if (it == (*d)->end() && op != "=")
            fail("VOLIA_KEY_NOT_FOUND", "Ключ словника не знайдено: " + *key);
          if (it != (*d)->end()) old = it->second;
        }
        else fail("VOLIA_INVALID_ASSIGNMENT_TARGET",
          "Можна змінювати лише елемент списку або словника");
      }
      if (op != "=") {
        if (op == "+=") {
          if (std::holds_alternative<std::string>(old->data) ||
            std::holds_alternative<std::string>(value->data)) value = string(display(old) +
              display(value));
          else if (auto left = std::get_if<ArrayRef>(&old->data)) {
            if (auto right = std::get_if<ArrayRef>(&value->data)) {
              if ((**left).size() + (**right).size() > MAX_COLLECTION_ITEMS)
                fail("VOLIA_COLLECTION_LIMIT",
                  "Об'єднаний список перевищує ліміт у 100000 елементів");
              auto joined = make_runtime_shared<ArrayStorage>(**left, volia::runtime::ContextAllocator<ValueRef>(runtime_context));
              joined->insert(joined->end(), (**right).begin(), (**right).end()); value =
                array(joined);
            } else value = number(as_number(old) + as_number(value));
          } else value = number(as_number(old) + as_number(value));
        } else if (op == "-=") value = number(as_number(old) - as_number(value));
        else if (op == "*=") value = number(as_number(old) * as_number(value));
        else if (op == "/=") {
          double divisor = as_number(value);
          if (divisor == 0) fail("VOLIA_DIVISION_BY_ZERO", "Ділення на нуль");
          value = number(as_number(old) / divisor);
        }
        else if (op == "%=") {
          double divisor = as_number(value);
          if (divisor == 0) fail("VOLIA_DIVISION_BY_ZERO", "Ділення на нуль");
          value = number(std::fmod(as_number(old), divisor));
        }
        else fail("VOLIA_UNKNOWN_OPERATOR", "Невідомий оператор присвоєння: " + op);
      }
      if (target->type == "Identifier") assign(name, value);
      else if (target->type == "Member") {
        auto declared = object_value->field_types.find(object_field_name);
        if (declared != object_value->field_types.end() && !declared->second.empty() &&
            !matches_type(value, declared->second))
          fail("VOLIA_TYPE_MISMATCH", "Поле '" + object_field_name +
            "' очікує значення типу '" + declared->second + "', отримано '" +
            value_type(value) + "'");
        object_value->fields[object_field_name] = value;
      }
      else if (auto a = std::get_if<ArrayRef>(&container_value->data)) { (**a)[resolved_index] =
        value; }
      else if (auto d = std::get_if<DictRef>(&container_value->data)) { auto key =
        std::get<std::string>(index_value->data); if ((**d).find(key) == (**d).end() && (**d).size()
          >= MAX_COLLECTION_ITEMS) fail("VOLIA_COLLECTION_LIMIT",
            "Словник перевищує ліміт у 100000 елементів"); (**d)[key] = value; }
      return;
    }
    if (n->type == "Print") { for (size_t i = 0; i < n->elements.size(); ++i) { if (i) std::cout <<
      " "; std::cout << display(eval(n->elements[i])); } std::cout << '\n'; return; }
    if (n->type == "If") {
      if (truthy(eval(child(n, "condition")))) execute(child(n, "then"));
      else execute(child(n, "otherwise"));
      return;
    }
    if (n->type == "IterableFor") {
      auto iterable = eval(child(n, "iterable")); auto a = std::get_if<ArrayRef>(&iterable->data);
      if (!a) fail("VOLIA_ITERABLE_REQUIRED", "Цикл для очікує список або діапазон");
      const std::string name = unquote(field(n, "name"));
      try { (void)lookup(name); throw
        std::runtime_error("Змінна циклу не може затіняти зовнішнє ім'я: " + name); }
      catch (const std::runtime_error& e) { if (std::string(e.what()).find("Невідома змінна:") != 0)
        throw; }
      auto snapshot = make_runtime_shared<ArrayStorage>(**a, volia::runtime::ContextAllocator<ValueRef>(runtime_context));
      ScopeGuard scope_guard(scopes); active_loop_vars.push_back(name);
      struct LoopNameGuard { std::vector<std::string>& names; ~LoopNameGuard() { names.pop_back(); }
        } loop_name_guard{active_loop_vars};
      std::size_t guard = 0;
      for (const auto& item : *snapshot) {
        if (++guard > MAX_LOOP_ITERATIONS) fail("VOLIA_EXECUTION_LIMIT",
          "Перевищено ліміт ітерацій (100000)");
        scopes.back()[name] = Binding{item, ""};
        try { execute(child(n, "body")); } catch (const ContinueSignal&) { continue; } catch (const
          BreakSignal&) { break; }
      }
      return;
    }
    if (n->type == "While") { std::size_t guard = 0; while (truthy(eval(child(n, "condition")))) {
      if (++guard > MAX_LOOP_ITERATIONS) fail("VOLIA_EXECUTION_LIMIT",
        "Перевищено ліміт ітерацій (100000)"); try { execute(child(n, "body")); } catch (const
          ContinueSignal&) { continue; } catch (const BreakSignal&) { break; } } return; }
    if (n->type == "TryCatch") {
      Node* attempt = child(n, "attempt");
      Node* handler = child(n, "handler");
      try {
        execute(attempt);
      } catch (const RuntimeFault& error) {
        ScopeGuard catch_scope(scopes);
        const std::string error_name = unquote(field(n, "errorName"));
        scopes.back()[error_name] = Binding{string(error.code + ": " + error.what()), "text"};
        execute(handler);
      } catch (const std::exception& error) {
        ScopeGuard catch_scope(scopes);
        const std::string error_name = unquote(field(n, "errorName"));
        scopes.back()[error_name] = Binding{string(error.what()), "text"};
        execute(handler);
      }
      return;
    }
    if (n->type == "Raise") {
      ValueRef value = eval(child(n, "value"));
      current_node = n;
      throw std::runtime_error(display(value) + " (викликано командою 'підняти')");
    }
    if (n->type == "Import") { execute_import(n); return; }
    if (n->type == "Return") { ValueRef value = child(n, "value") ? eval(child(n, "value")) :
      make(); current_node = n; throw ReturnSignal{value, n->start}; }
    if (n->type == "Break") throw BreakSignal{n->start};
    if (n->type == "Continue") throw ContinueSignal{n->start};
    if (n->type == "Pass") return;
    if (n->type == "ExpressionStatement") { (void)eval(child(n, "expression")); return; }
    fail("VOLIA_UNSUPPORTED_STATEMENT", "Непідтримуваний оператор AST: " + n->type);
  }
 public:
  int run(Node* root, const std::string& source_path = "", bool indent = false) {
    runtime_context = volia::runtime::Context{};
    executed_nodes = 0;
    call_depth = 0;
    indentation_syntax = indent;
    std::error_code ec;
    if (!source_path.empty()) {
      current_source_path = std::filesystem::weakly_canonical(
        std::filesystem::u8path(source_path), ec);
      if (ec) current_source_path =
        std::filesystem::absolute(std::filesystem::u8path(source_path), ec).lexically_normal();
      const std::string entry_key = current_source_path.generic_string();
      module_cache[entry_key] = 1;
      module_load_stack.push_back(entry_key);
      module_count = 1;
    }
    try {
      execute(root);
      if (!module_load_stack.empty()) {
        const std::string entry_key = module_load_stack.front();
        module_cache[entry_key] = 2;
        module_load_stack.clear();
      }
      return 0;
    }
    catch (const ReturnSignal& e) { std::cerr << "VOLIA_RETURN_OUTSIDE_FUNCTION (" <<
      e.position.line << ":" << e.position.col << "): повернення поза функцією\n"; return 1; }
    catch (const BreakSignal& e) { std::cerr << "VOLIA_BREAK_OUTSIDE_LOOP (" << e.position.line <<
      ":" << e.position.col << "): переривання поза циклом\n"; return 1; }
    catch (const ContinueSignal& e) { std::cerr << "VOLIA_CONTINUE_OUTSIDE_LOOP (" <<
      e.position.line << ":" << e.position.col << "): продовження поза циклом\n"; return 1; }
    catch (const RuntimeFault& e) { std::cerr << e.code << " (" << e.p.line << ":" << e.p.col <<
      "): " << e.what() << '\n'; return 1; }
    catch (const Err& e) { std::cerr << e.code << " (" << e.p.line << ":" << e.p.col << "): " <<
      e.what() << '\n'; return 1; }
    catch (const std::exception& e) { Pos p = current_node ? current_node->start : Pos{}; std::cerr
      << "VOLIA_RUNTIME_ERROR (" << p.line << ":" << p.col << "): " << e.what() << '\n'; return 1; }
  }
};
