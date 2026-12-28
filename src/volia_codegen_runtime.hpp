#pragma once

// Public value API for native generated C++. / Публічний API значень для згенерованого C++.
// Reuses RuntimeValue, ValueRef, ArrayRef, and DictRef. / Повторно використовує RuntimeValue, ValueRef, ArrayRef і DictRef.
// Keep one Runtime instance alive for all its values. / Зберігайте один екземпляр Runtime протягом життя всіх його значень.

#include "volia_runtime.hpp"
#include "volia_unicode.hpp"
#include "volia_lexer.hpp"
#include <cmath>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>
#include <random>
#include <limits>

namespace volia::native_codegen {

class Runtime {
    volia::runtime::Context context_;
    std::string last_fs_error_;

    template <typename T, typename... Args>
    std::shared_ptr<T> allocate(Args&&... args) {
        return std::allocate_shared<T>(
            volia::runtime::ContextAllocator<T>(context_),
            std::forward<Args>(args)...);
    }


    static const char* english_error(const char* message) {
        static const std::unordered_map<std::string, const char*> translations = {
      {"Порожнє посилання на значення Волі", "Null reference to a Volia value"},
      {"Очікувалося числове значення", "A numeric value was expected"},
      {"Порожнє посилання в операції додавання", "Null reference in addition operation"},
      {"Для додавання чисел потрібні два числа", "Numeric addition requires two numbers"},
      {"Для об'єднання тексту потрібні два тексти", "Text concatenation requires two text values"},
      {"Для об'єднання списків потрібні два списки", "List concatenation requires two lists"},
      {"Перевищено максимальну кількість елементів колекції", "The maximum collection item count was exceeded"},
      {"Несумісні типи для операції додавання", "Incompatible types for addition"},
      {"Ділення на нуль", "Division by zero"},
      {"Остача від ділення на нуль", "Remainder by zero"},
      {"Операція остачі потребує цілих чисел", "The remainder operation requires integers"},
      {"Неможливо порівняти порожнє посилання", "Cannot compare a null reference"},
      {"Порівнюються значення несумісних типів", "Values of incompatible types are being compared"},
      {"Операція порівняння не підтримує цей тип", "This type does not support comparison"},
      {"Порожнє значення у словнику", "Null value in dictionary"},
      {"Повторюваний ключ словника", "Duplicate dictionary key"},
      {"Логічне значення не перетворюється на число", "A Boolean value cannot be converted to a number"},
      {"Не вдалося перетворити значення на число", "Failed to convert the value to a number"},
      {"Не вдалося перетворити значення на скінченне число", "Failed to convert the value to a finite number"},
      {"Довжина доступна лише для тексту, списку або словника", "Length is available only for text, lists, or dictionaries"},
      {"Порожнє посилання в операції індексації", "Null reference in indexing operation"},
      {"Індекс списку має бути цілим числом", "A list index must be an integer"},
      {"Індекс списку поза межами", "List index is out of range"},
      {"Ключ словника має бути текстом", "Dictionary keys must be text"},
      {"Ключ словника не знайдено", "Dictionary key was not found"},
      {"Індекс тексту має бути цілим числом", "A text index must be an integer"},
      {"Індекс тексту поза межами", "Text index is out of range"},
      {"Індексувати можна лише список, словник або текст", "Only lists, dictionaries, and text can be indexed"},
      {"Порожнє посилання в операції запису за індексом", "Null reference in indexed assignment"},
      {"Запис за індексом доступний лише для списку або словника", "Indexed assignment is available only for lists or dictionaries"},
      {"Корінь від від'ємного числа не визначений у дійсних числах", "The square root of a negative number is not defined over the real numbers"},
      {"Список порожній", "The list is empty"},
      {"Текст порожній", "The text is empty"},
      {"Перший елемент доступний лише для тексту або списку", "The first element is available only for text or lists"},
      {"Останній елемент доступний лише для тексту або списку", "The last element is available only for text or lists"},
      {"Сума очікує список чисел", "Sum expects a list of numbers"},
      {"Середнє очікує непорожній список чисел", "Average expects a non-empty list of numbers"},
      {"Обернення підтримує лише текст або список", "Reverse supports only text or lists"},
      {"Сортування очікує список", "Sort expects a list"},
      {"Обрізання пробілів очікує текст", "Trimming expects text"},
      {"Непідтримуваний бінарний оператор у native codegen", "Unsupported binary operator in native code generation"},
      {"Непідтримуваний унарний оператор у native codegen", "Unsupported unary operator in native code generation"},
      {"Неправильна кількість аргументів вбудованої функції", "Incorrect number of built-in function arguments"},
      {"Функція «лексеми» очікує текст", "The lexemes function expects text"},
      {"Межі випадкового цілого мають бути цілими числами в межах int", "Random integer bounds must be integers within the int range"},
      {"Мінімальна межа не може перевищувати максимальну", "The lower bound cannot exceed the upper bound"},
      {"Функція перевірити очікує умову та необов'язкове повідомлення", "The assert function expects a condition and an optional message"},
      {"Перевірка не пройдена", "Assertion failed"},
      {"Порожнє текстове значення", "Empty text value"},
      {"Перетворення регістру очікує текст", "Case conversion expects text"},
      {"Функція діапазон очікує 1, 2 або 3 аргументи", "The range function expects 1, 2, or 3 arguments"},
      {"Межі та крок діапазону мають бути скінченними числами", "Range bounds and step must be finite numbers"},
      {"Крок діапазону не може дорівнювати нулю", "Range step cannot be zero"},
      {"Діапазон перевищує ліміт елементів", "The range exceeds the item limit"},
      {"Функція очікує словник першим аргументом", "The function expects a dictionary as its first argument"},
      {"Функція мінімум/максимум очікує хоча б один аргумент", "The min/max function expects at least one argument"},
      {"Мінімум не може бути більшим за максимум", "Minimum cannot be greater than maximum"},
      {"Функція очікує список", "The function expects a list"},
      {"Функція елемент_або очікує список", "The element_or function expects a list"},
      {"Індекс має бути цілим числом", "The index must be an integer"},
      {"Функція зріз очікує список", "The slice function expects a list"},
      {"Функція видалити_за_індексом очікує список", "The delete_by_index function expects a list"},
      {"Функція додати очікує список", "The add function expects a list"},
      {"Функція вставити_за_індексом очікує список", "The insert_at_index function expects a list"},
      {"Індекс вставки має бути цілим числом", "The insertion index must be an integer"},
      {"Не можна видалити елемент із порожнього списку", "Cannot remove an element from an empty list"},
      {"Функція очистити очікує список або словник", "The clear function expects a list or dictionary"},
      {"Пошук у тексті очікує текст", "Text search expects text"},
      {"Функція містить очікує текст, список або словник", "The contains function expects text, a list, or a dictionary"},
      {"Очікувалося текстове значення", "A text value was expected"},
      {"Порожній роздільник", "The separator is empty"},
      {"Роздільник має бути текстом", "The separator must be text"},
      {"Порожнє посилання на список", "Null list reference"},
      {"Другий аргумент має бути списком", "The second argument must be a list"},
      {"Склеїти текст можна лише зі списку текстових значень", "Text joining requires a list of text values"},
      {"Порожній аргумент текстової функції", "Empty argument in text function"},
      {"Функція очікує текст першим аргументом", "The function expects text as its first argument"},
      {"Кількість повторень має бути цілим числом від 0 до 100000", "Repeat count must be an integer from 0 to 100000"},
      {"Результат повторення тексту завеликий", "Repeated text result is too large"},
      {"Функція очікує щонайменше один аргумент", "The function expects at least one argument"},
      {"Логарифм визначений лише для додатних чисел", "Logarithm is defined only for positive numbers"},
      {"Шлях до файлу має бути текстом", "The file path must be text"},
      {"Не вдалося прочитати файл", "Failed to read the file"},
      {"Помилка читання файлу", "File read error"},
      {"Шлях має бути текстом", "The path must be text"},
      {"Шляхи мають бути текстом", "Paths must be text"},
      {"Невідома або ще не реалізована вбудована функція native codegen", "Unknown or unimplemented native code generation built-in"},
      {"Ітерація підтримує список, словник або текст", "Iteration supports lists, dictionaries, or text"},
      {"Цей тип значення ще не підтримує друк у native codegen API", "This value type is not yet printable through the native code generation API"}
        };
        const auto found = translations.find(message ? message : "");
        return found == translations.end() ? "Native runtime operation failed." : found->second;
    }

    [[noreturn]] static void type_error(const char* message) {
        const std::string original = message ? message : "Runtime error";
        if (original.find("English:") != std::string::npos)
            throw std::runtime_error(original);
        throw std::runtime_error(original + " | English: " + english_error(message));
    }

    static double number_value(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        const auto* number = std::get_if<double>(&value->data);
        if (!number) type_error("Очікувалося числове значення");
        return *number;
    }

    static std::size_t utf8_width(const std::string& source, std::size_t offset) {
        const unsigned char lead = static_cast<unsigned char>(source[offset]);
        const std::size_t width = lead < 0x80 ? 1 :
            (lead < 0xE0 ? 2 : (lead < 0xF0 ? 3 : 4));
        return std::min(width, source.size() - offset);
    }

public:
    Runtime() = default;
    explicit Runtime(const volia::runtime::Limits& limits) {
        context_.limits = limits;
    }

    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    Runtime(Runtime&&) = delete;
    Runtime& operator=(Runtime&&) = delete;

    volia::runtime::Context& context() noexcept { return context_; }
    const volia::runtime::Context& context() const noexcept { return context_; }

    ValueRef null() { return allocate<RuntimeValue>(); }
    ValueRef number(double value) { return allocate<RuntimeValue>(value); }
    ValueRef u32(volia::runtime::U32 value) { return allocate<RuntimeValue>(value); }
    ValueRef boolean(bool value) { return allocate<RuntimeValue>(value); }
    ValueRef text(std::string value) {
        return allocate<RuntimeValue>(std::move(value));
    }

    ValueRef list() {
        auto storage = allocate<ArrayStorage>(
            volia::runtime::ContextAllocator<ValueRef>(context_));
        return allocate<RuntimeValue>(std::move(storage));
    }

    ValueRef dictionary() {
        auto storage = allocate<DictStorage>(
            std::less<std::string>(),
            volia::runtime::ContextAllocator<DictValue>(context_));
        return allocate<RuntimeValue>(std::move(storage));
    }

    ValueRef add(const ValueRef& left, const ValueRef& right) {
        if (!left || !right) type_error("Порожнє посилання в операції додавання");
        if (const auto* a = std::get_if<volia::runtime::U32>(&left->data)) {
            const auto* b = std::get_if<volia::runtime::U32>(&right->data);
            if (!b) type_error("Для u32-додавання потрібні два значення u32");
            return u32(a->wrapping_add(*b));
        }
        if (const auto* a = std::get_if<double>(&left->data)) {
            const auto* b = std::get_if<double>(&right->data);
            if (!b) type_error("Для додавання чисел потрібні два числа");
            return number(*a + *b);
        }
        if (const auto* a = std::get_if<std::string>(&left->data)) {
            const auto* b = std::get_if<std::string>(&right->data);
            if (!b) type_error("Для об'єднання тексту потрібні два тексти");
            return text(*a + *b);
        }
        if (const auto* a = std::get_if<ArrayRef>(&left->data)) {
            const auto* b = std::get_if<ArrayRef>(&right->data);
            if (!b) type_error("Для об'єднання списків потрібні два списки");
            auto result = allocate<ArrayStorage>(
                volia::runtime::ContextAllocator<ValueRef>(context_));
            if ((*b)->size() > context_.limits.max_collection_items ||
                (*a)->size() > context_.limits.max_collection_items - (*b)->size())
                type_error("Перевищено максимальну кількість елементів колекції");
            result->insert(result->end(), (*a)->begin(), (*a)->end());
            result->insert(result->end(), (*b)->begin(), (*b)->end());
            return allocate<RuntimeValue>(std::move(result));
        }
        type_error("Несумісні типи для операції додавання");
    }

    ValueRef divide(const ValueRef& left, const ValueRef& right) {
        const double divisor = number_value(right);
        if (divisor == 0.0) type_error("Ділення на нуль");
        return number(number_value(left) / divisor);
    }

    ValueRef modulo(const ValueRef& left, const ValueRef& right) {
        const double a = number_value(left);
        const double b = number_value(right);
        if (b == 0.0) type_error("Остача від ділення на нуль");
        return number(std::fmod(a, b));
    }

    ValueRef subtract(const ValueRef& left, const ValueRef& right) {
        if (left && right) {
            if (const auto* a = std::get_if<volia::runtime::U32>(&left->data)) {
                const auto* b = std::get_if<volia::runtime::U32>(&right->data);
                if (!b) type_error("Для u32-віднімання потрібні два значення u32");
                return u32(a->wrapping_sub(*b));
            }
        }
        return number(number_value(left) - number_value(right));
    }

    ValueRef multiply(const ValueRef& left, const ValueRef& right) {
        if (left && right) {
            if (const auto* a = std::get_if<volia::runtime::U32>(&left->data)) {
                const auto* b = std::get_if<volia::runtime::U32>(&right->data);
                if (!b) type_error("Для u32-множення потрібні два значення u32");
                return u32(a->wrapping_mul(*b));
            }
        }
        return number(number_value(left) * number_value(right));
    }

    ValueRef power(const ValueRef& left, const ValueRef& right) {
        return number(std::pow(number_value(left), number_value(right)));
    }

    ValueRef negate(const ValueRef& value) {
        return number(-number_value(value));
    }

    bool truthy(const ValueRef& value) const {
        if (!value || std::holds_alternative<std::monostate>(value->data)) return false;
        if (const auto* p = std::get_if<bool>(&value->data)) return *p;
        if (const auto* p = std::get_if<double>(&value->data))
            return *p != 0.0 && !std::isnan(*p);
        if (const auto* p = std::get_if<volia::runtime::U32>(&value->data))
            return p->value != 0u;
        if (const auto* p = std::get_if<std::string>(&value->data)) return !p->empty();
        if (const auto* p = std::get_if<ArrayRef>(&value->data)) return !(*p)->empty();
        if (const auto* p = std::get_if<DictRef>(&value->data)) return !(*p)->empty();
        return false;
    }

    bool equal(const ValueRef& left, const ValueRef& right) const {
        if (!left || !right) return !left && !right;
        if (left->data.index() != right->data.index()) return false;
        if (std::holds_alternative<std::monostate>(left->data)) return true;
        if (const auto* p = std::get_if<double>(&left->data))
            return *p == std::get<double>(right->data);
        if (const auto* p = std::get_if<volia::runtime::U32>(&left->data))
            return p->value == std::get<volia::runtime::U32>(right->data).value;
        if (const auto* p = std::get_if<bool>(&left->data))
            return *p == std::get<bool>(right->data);
        if (const auto* p = std::get_if<std::string>(&left->data))
            return *p == std::get<std::string>(right->data);
        if (const auto* p = std::get_if<ArrayRef>(&left->data)) {
            const auto& a = **p;
            const auto& b = *std::get<ArrayRef>(right->data);
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (!equal(a[i], b[i])) return false;
            return true;
        }
        if (const auto* p = std::get_if<DictRef>(&left->data)) {
            const auto& a = **p;
            const auto& b = *std::get<DictRef>(right->data);
            if (a.size() != b.size()) return false;
            for (const auto& entry : a) {
                const auto found = b.find(entry.first);
                if (found == b.end() || !equal(entry.second, found->second))
                    return false;
            }
            return true;
        }
        return false;
    }

    bool less(const ValueRef& left, const ValueRef& right) const {
        if (!left || !right) type_error("Неможливо порівняти порожнє посилання");
        if (const auto* a = std::get_if<volia::runtime::U32>(&left->data)) {
            const auto* b = std::get_if<volia::runtime::U32>(&right->data);
            if (!b) type_error("Порівнюються значення несумісних типів");
            return a->value < b->value;
        }
        if (const auto* a = std::get_if<double>(&left->data)) {
            const auto* b = std::get_if<double>(&right->data);
            if (!b) type_error("Порівнюються значення несумісних типів");
            return *a < *b;
        }
        if (const auto* a = std::get_if<std::string>(&left->data)) {
            const auto* b = std::get_if<std::string>(&right->data);
            if (!b) type_error("Порівнюються значення несумісних типів");
            return *a < *b;
        }
        type_error("Операція порівняння не підтримує цей тип");
    }

    bool not_equal(const ValueRef& left, const ValueRef& right) const {
        return !equal(left, right);
    }

    bool greater(const ValueRef& left, const ValueRef& right) const {
        return less(right, left);
    }

    bool less_equal(const ValueRef& left, const ValueRef& right) const {
        return !less(right, left);
    }

    bool greater_equal(const ValueRef& left, const ValueRef& right) const {
        return !less(left, right);
    }

    ValueRef make_list(const std::vector<ValueRef>& values) {
        if (!context_.check_collection_size(values.size()))
            type_error(context_.error.message);
        auto storage = allocate<ArrayStorage>(
            volia::runtime::ContextAllocator<ValueRef>(context_));
        storage->insert(storage->end(), values.begin(), values.end());
        return allocate<RuntimeValue>(std::move(storage));
    }

    ValueRef make_dictionary(
        const std::vector<std::pair<std::string, ValueRef>>& entries) {
        if (!context_.check_collection_size(entries.size()))
            type_error(context_.error.message);
        auto storage = allocate<DictStorage>(
            std::less<std::string>(),
            volia::runtime::ContextAllocator<DictValue>(context_));
        for (const auto& entry : entries) {
            if (!entry.second) type_error("Порожнє значення у словнику");
            if (!storage->emplace(entry.first, entry.second).second)
                type_error("Повторюваний ключ словника");
        }
        return allocate<RuntimeValue>(std::move(storage));
    }

    ValueRef to_number(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        if (std::holds_alternative<double>(value->data)) return value;
        if (const auto* integer = std::get_if<volia::runtime::U32>(&value->data))
            return number(static_cast<double>(integer->value));
        if (std::holds_alternative<bool>(value->data))
            type_error("Логічне значення не перетворюється на число");
        if (const auto* source = std::get_if<std::string>(&value->data)) {
            std::size_t consumed = 0;
            double converted = 0.0;
            try {
                converted = std::stod(*source, &consumed);
            } catch (...) {
                type_error("Не вдалося перетворити значення на число");
            }
            while (consumed < source->size() &&
                   std::isspace(static_cast<unsigned char>((*source)[consumed])))
                ++consumed;
            if (consumed != source->size() || !std::isfinite(converted))
                type_error("Не вдалося перетворити значення на скінченне число");
            return number(converted);
        }
        type_error("Не вдалося перетворити значення на число");
    }

    ValueRef to_text(const ValueRef& value) {
        std::ostringstream out;
        print(value, out);
        return allocate<RuntimeValue>(out.str());
    }

    std::size_t length(const ValueRef& value) const {
        if (!value) type_error("Порожнє посилання на значення Волі");
        if (const auto* p = std::get_if<ArrayRef>(&value->data)) return (*p)->size();
        if (const auto* p = std::get_if<DictRef>(&value->data)) return (*p)->size();
        if (const auto* p = std::get_if<std::string>(&value->data)) {
            std::size_t count = 0;
            for (std::size_t offset = 0; offset < p->size();) {
                offset += utf8_width(*p, offset);
                ++count;
            }
            return count;
        }
        type_error("Довжина доступна лише для тексту, списку або словника");
    }

    ValueRef index(const ValueRef& container, const ValueRef& key) {
        if (!container || !key) type_error("Порожнє посилання в операції індексації");
        if (const auto* list_value = std::get_if<ArrayRef>(&container->data)) {
            const double raw = number_value(key);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
                type_error("Індекс списку має бути цілим числом");
            const double size = static_cast<double>((*list_value)->size());
            const double adjusted = raw < 0.0 ? raw + size : raw;
            if (adjusted < 0.0 || adjusted >= size)
                type_error("Індекс списку поза межами");
            return (*list_value)->at(static_cast<std::size_t>(adjusted));
        }
        if (const auto* dict_value = std::get_if<DictRef>(&container->data)) {
            const auto* text_key = std::get_if<std::string>(&key->data);
            if (!text_key) type_error("Ключ словника має бути текстом");
            const auto found = (*dict_value)->find(*text_key);
            if (found == (*dict_value)->end()) type_error("Ключ словника не знайдено");
            return found->second;
        }
        if (const auto* text_value = std::get_if<std::string>(&container->data)) {
            const double raw = number_value(key);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
                type_error("Індекс тексту має бути цілим числом");
            const double count = static_cast<double>(length(container));
            const double adjusted = raw < 0.0 ? raw + count : raw;
            if (adjusted < 0.0 || adjusted >= count)
                type_error("Індекс тексту поза межами");
            std::size_t offset = 0;
            for (std::size_t current = 0; current < static_cast<std::size_t>(adjusted); ++current)
                offset += utf8_width(*text_value, offset);
            return text(text_value->substr(offset, utf8_width(*text_value, offset)));
        }
        type_error("Індексувати можна лише список, словник або текст");
    }

    void set_index(const ValueRef& container, const ValueRef& key,
                   const ValueRef& value) {
        if (!container || !key || !value)
            type_error("Порожнє посилання в операції запису за індексом");
        if (const auto* list_value = std::get_if<ArrayRef>(&container->data)) {
            const double raw = number_value(key);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
                type_error("Індекс списку має бути цілим числом");
            const double size = static_cast<double>((*list_value)->size());
            const double adjusted = raw < 0.0 ? raw + size : raw;
            if (adjusted < 0.0 || adjusted >= size)
                type_error("Індекс списку поза межами");
            (*list_value)->at(static_cast<std::size_t>(adjusted)) = value;
            return;
        }
        if (const auto* dict_value = std::get_if<DictRef>(&container->data)) {
            const auto* text_key = std::get_if<std::string>(&key->data);
            if (!text_key) type_error("Ключ словника має бути текстом");
            const auto existing = (*dict_value)->find(*text_key);
            if (existing == (*dict_value)->end() &&
                !context_.check_collection_size((*dict_value)->size() + 1))
                type_error(context_.error.message);
            (*dict_value)->insert_or_assign(*text_key, value);
            return;
        }
        type_error("Запис за індексом доступний лише для списку або словника");
    }

    ValueRef logical_not(const ValueRef& value) {
        return boolean(!truthy(value));
    }

    ValueRef absolute(const ValueRef& value) {
        return number(std::fabs(number_value(value)));
    }

    ValueRef square_root(const ValueRef& value) {
        const double input = number_value(value);
        if (input < 0.0) type_error("Корінь від від'ємного числа не визначений у дійсних числах");
        return number(std::sqrt(input));
    }

    ValueRef rounded(const ValueRef& value) {
        return number(std::round(number_value(value)));
    }

    ValueRef floor_value(const ValueRef& value) {
        return number(std::floor(number_value(value)));
    }

    ValueRef ceil_value(const ValueRef& value) {
        return number(std::ceil(number_value(value)));
    }

    ValueRef first(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        if (const auto* list_value = std::get_if<ArrayRef>(&value->data)) {
            if ((*list_value)->empty()) type_error("Список порожній");
            return (*list_value)->front();
        }
        if (const auto* text_value = std::get_if<std::string>(&value->data)) {
            if (text_value->empty()) type_error("Текст порожній");
            return text(text_value->substr(0, utf8_width(*text_value, 0)));
        }
        type_error("Перший елемент доступний лише для тексту або списку");
    }

    ValueRef last(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        if (const auto* list_value = std::get_if<ArrayRef>(&value->data)) {
            if ((*list_value)->empty()) type_error("Список порожній");
            return (*list_value)->back();
        }
        if (const auto* text_value = std::get_if<std::string>(&value->data)) {
            if (text_value->empty()) type_error("Текст порожній");
            std::size_t start = text_value->size() - 1;
            while (start > 0 &&
                   (static_cast<unsigned char>((*text_value)[start]) & 0xC0) == 0x80)
                --start;
            return text(text_value->substr(start));
        }
        type_error("Останній елемент доступний лише для тексту або списку");
    }

    ValueRef sum(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        const auto* list_value = std::get_if<ArrayRef>(&value->data);
        if (!list_value) type_error("Сума очікує список чисел");
        double total = 0.0;
        for (const auto& item : **list_value) total += number_value(item);
        return number(total);
    }

    ValueRef average(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        const auto* list_value = std::get_if<ArrayRef>(&value->data);
        if (!list_value || (*list_value)->empty())
            type_error("Середнє очікує непорожній список чисел");
        return number(number_value(sum(value)) /
                      static_cast<double>((*list_value)->size()));
    }

    ValueRef reversed(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        if (const auto* list_value = std::get_if<ArrayRef>(&value->data)) {
            std::vector<ValueRef> items((*list_value)->rbegin(), (*list_value)->rend());
            return make_list(items);
        }
        if (const auto* text_value = std::get_if<std::string>(&value->data)) {
            std::vector<std::string> characters;
            for (std::size_t offset = 0; offset < text_value->size();) {
                const std::size_t width = utf8_width(*text_value, offset);
                characters.push_back(text_value->substr(offset, width));
                offset += width;
            }
            std::string result;
            for (auto it = characters.rbegin(); it != characters.rend(); ++it)
                result += *it;
            return text(std::move(result));
        }
        type_error("Обернення підтримує лише текст або список");
    }

    ValueRef sorted(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        const auto* list_value = std::get_if<ArrayRef>(&value->data);
        if (!list_value) type_error("Сортування очікує список");
        std::vector<ValueRef> items((*list_value)->begin(), (*list_value)->end());
        if (!items.empty()) {
            const bool numeric = items.front() &&
                std::holds_alternative<double>(items.front()->data);
            const bool textual = items.front() &&
                std::holds_alternative<std::string>(items.front()->data);
            if (!numeric && !textual)
                type_error("Сортування підтримує лише список чисел або лише тексту");
            for (const auto& item : items) {
                if (!item || (numeric && !std::holds_alternative<double>(item->data)) ||
                    (textual && !std::holds_alternative<std::string>(item->data)))
                    type_error("Сортування підтримує лише однорідний список чисел або тексту");
            }
        }
        std::sort(items.begin(), items.end(), [this](const ValueRef& a, const ValueRef& b) {
            return less(a, b);
        });
        return make_list(items);
    }

    ValueRef trim(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        const auto* input = std::get_if<std::string>(&value->data);
        if (!input) type_error("Обрізання пробілів очікує текст");
        const auto is_trim_whitespace = [](unsigned char ch) {
            return ch == ' ' || ch == '\\t' || ch == '\\r' || ch == '\\n';
        };
        const auto first_char = std::find_if_not(input->begin(), input->end(),
            is_trim_whitespace);
        const auto last_char = std::find_if_not(input->rbegin(), input->rend(),
            is_trim_whitespace).base();
        if (first_char >= last_char) return text("");
        return text(std::string(first_char, last_char));
    }

    // Single dispatch surface for generated expressions. All results remain ValueRef. / Єдина точка диспетчеризації згенерованих виразів. Усі результати залишаються ValueRef.
    ValueRef binary(const std::string& operation,
                    const ValueRef& left, const ValueRef& right) {
        if (operation == "&" || operation == "|" || operation == "^" ||
            operation == "<<" || operation == ">>") {
            const auto* a = left ? std::get_if<volia::runtime::U32>(&left->data) : nullptr;
            const auto* b = right ? std::get_if<volia::runtime::U32>(&right->data) : nullptr;
            if (!a || !b) type_error("Бітові операції потребують два значення u32");
            if (operation == "&") return u32(a->bit_and(*b));
            if (operation == "|") return u32(a->bit_or(*b));
            if (operation == "^") return u32(a->bit_xor(*b));
            if (operation == "<<") return u32(a->shift_left(b->value));
            return u32(a->shift_right(b->value));
        }
        if (operation == "+") return add(left, right);
        if (operation == "-") return subtract(left, right);
        if (operation == "*") return multiply(left, right);
        if (operation == "/") return divide(left, right);
        if (operation == "%") return modulo(left, right);
        if (operation == "**") return power(left, right);
        if (operation == "==") return boolean(equal(left, right));
        if (operation == "!=") return boolean(not_equal(left, right));
        if (operation == "<") return boolean(less(left, right));
        if (operation == ">") return boolean(greater(left, right));
        if (operation == "<=") return boolean(less_equal(left, right));
        if (operation == ">=") return boolean(greater_equal(left, right));
        if (operation == "і" || operation == "&&")
            return boolean(truthy(left) && truthy(right));
        if (operation == "або" || operation == "||")
            return boolean(truthy(left) || truthy(right));
        type_error("Непідтримуваний бінарний оператор у native codegen");
    }

    // Lazy logical helpers preserve Volia short-circuit evaluation. / Ліниві логічні допоміжні функції зберігають коротке обчислення виразів Volia.
    template <typename Left, typename Right>
    ValueRef logical_and(Left&& left, Right&& right) {
        ValueRef first_value = left();
        if (!truthy(first_value)) return boolean(false);
        return boolean(truthy(right()));
    }

    template <typename Left, typename Right>
    ValueRef logical_or(Left&& left, Right&& right) {
        ValueRef first_value = left();
        if (truthy(first_value)) return boolean(true);
        return boolean(truthy(right()));
    }

    ValueRef unary(const std::string& operation, const ValueRef& value) {
        if (operation == "~") {
            const auto* item = value ? std::get_if<volia::runtime::U32>(&value->data) : nullptr;
            if (!item) type_error("Оператор ~ потребує u32");
            return u32(item->bit_not());
        }
        if (operation == "-") return negate(value);
        if (operation == "!" || operation == "не") return logical_not(value);
        if (operation == "+") {
            number_value(value);
            return value;
        }
        type_error("Непідтримуваний унарний оператор у native codegen");
    }

    ValueRef call_builtin(const std::string& name,
                         const std::vector<ValueRef>& args) {
        auto require = [&](std::size_t count) {
            if (args.size() != count)
                type_error("Неправильна кількість аргументів вбудованої функції");
        };
        if (name == "порожньо" || name == "null") {
            require(0); return null();
        }
        if (name == "лексеми") {
            require(1);
            const auto* source = args[0]
                ? std::get_if<std::string>(&args[0]->data) : nullptr;
            if (!source) type_error("Функція «лексеми» очікує текст");
            return text(volia_tokenize(*source));
        }
        if (name == "друк") {
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (i) std::cout << ' ';
                print(args[i], std::cout);
            }
            std::cout << '\n';
            return null();
        }
        if (name == "випадкове_ціле") {
            require(2);
            const double lower = number_value(args[0]);
            const double upper = number_value(args[1]);
            if (!std::isfinite(lower) || !std::isfinite(upper) ||
                std::floor(lower) != lower || std::floor(upper) != upper ||
                lower < static_cast<double>(std::numeric_limits<int>::min()) ||
                lower > static_cast<double>(std::numeric_limits<int>::max()) ||
                upper < static_cast<double>(std::numeric_limits<int>::min()) ||
                upper > static_cast<double>(std::numeric_limits<int>::max()))
                type_error("Межі випадкового цілого мають бути цілими числами в межах int");
            if (lower > upper) type_error("Мінімальна межа не може перевищувати максимальну");
            static std::mt19937 generator(std::random_device{}());
            return number(static_cast<double>(std::uniform_int_distribution<int>(
                static_cast<int>(lower), static_cast<int>(upper))(generator)));
        }
        if (name == "логічне") {
            require(1); return boolean(truthy(args[0]));
        }
        if (name == "перевірити") {
            if (args.empty() || args.size() > 2)
                type_error("Функція перевірити очікує умову та необов'язкове повідомлення");
            if (!truthy(args[0])) {
                if (args.size() == 2) {
                    const ValueRef message = to_text(args[1]);
                    const auto* text_message = std::get_if<std::string>(&message->data);
                    throw std::runtime_error(text_message ? *text_message : "Перевірка не пройдена");
                }
                type_error("Перевірка не пройдена");
            }
            return boolean(true);
        }
        if (name == "тип") {
            require(1);
            if (!args[0] || std::holds_alternative<std::monostate>(args[0]->data)) return text("null");
            if (std::holds_alternative<double>(args[0]->data)) return text("число");
            if (std::holds_alternative<volia::runtime::U32>(args[0]->data)) return text("u32");
            if (std::holds_alternative<std::string>(args[0]->data)) return text("текст");
            if (std::holds_alternative<bool>(args[0]->data)) return text("логічне значення");
            if (std::holds_alternative<ArrayRef>(args[0]->data)) return text("список");
            if (std::holds_alternative<DictRef>(args[0]->data)) return text("словник");
            return text("функція");
        }
        if (name == "верхній_регістр" || name == "нижній_регістр") {
            require(1);
            const ValueRef text_value = to_text(args[0]);
            const auto* value = std::get_if<std::string>(&text_value->data);
            if (!value) type_error("Не вдалося отримати текстове подання значення");
            return text(name == "верхній_регістр"
                ? volia_unicode::uppercase(*value)
                : volia_unicode::lowercase(*value));
        }
        if (name == "довжина" || name == "розмір" ||
            name == "length" || name == "len") {
            require(1); return number(static_cast<double>(length(args[0])));
        }
        if (name == "діапазон" || name == "range") {
            if (args.empty() || args.size() > 3)
                type_error("Функція діапазон очікує 1, 2 або 3 аргументи");
            const double start = args.size() == 1 ? 0.0 : number_value(args[0]);
            const double finish = args.size() == 1 ? number_value(args[0]) : number_value(args[1]);
            const double step = args.size() == 3 ? number_value(args[2]) : 1.0;
            if (!std::isfinite(start) || !std::isfinite(finish) || !std::isfinite(step))
                type_error("Межі та крок діапазону мають бути скінченними числами");
            if (step == 0.0) type_error("Крок діапазону не може дорівнювати нулю");
            std::vector<ValueRef> values;
            for (double current = start;
                 step > 0.0 ? current < finish : current > finish;
                 current += step) {
                if (values.size() >= context_.limits.max_collection_items)
                    type_error("Діапазон перевищує ліміт елементів");
                values.push_back(number(current));
            }
            return make_list(values);
        }
        if (name == "містить_ключ" || name == "значення_або" ||
            name == "ключі" || name == "значення" || name == "видалити_ключ") {
            const bool listing = name == "ключі" || name == "значення";
            require(listing ? 1 : (name == "значення_або" ? 3 : 2));
            const auto* dictionary_value = args[0]
                ? std::get_if<DictRef>(&args[0]->data) : nullptr;
            if (!dictionary_value) type_error("Функція очікує словник першим аргументом");
            std::string key;
            if (!listing) {
                const auto* text_key = args[1]
                    ? std::get_if<std::string>(&args[1]->data) : nullptr;
                if (!text_key) type_error("Ключ словника має бути текстом");
                key = *text_key;
            }
            if (name == "містить_ключ")
                return boolean((*dictionary_value)->find(key) != (*dictionary_value)->end());
            if (name == "значення_або") {
                const auto found = (*dictionary_value)->find(key);
                return found == (*dictionary_value)->end() ? args[2] : found->second;
            }
            if (name == "ключі") {
                std::vector<ValueRef> result;
                result.reserve((*dictionary_value)->size());
                for (const auto& entry : **dictionary_value) result.push_back(text(entry.first));
                return make_list(result);
            }
            if (name == "значення") {
                std::vector<ValueRef> result;
                result.reserve((*dictionary_value)->size());
                for (const auto& entry : **dictionary_value) result.push_back(entry.second);
                return make_list(result);
            }
            const auto found = (*dictionary_value)->find(key);
            if (found == (*dictionary_value)->end())
                type_error("Ключ словника не знайдено");
            (*dictionary_value)->erase(found);
            return null();
        }
        if (name == "abs") { require(1); return absolute(args[0]); }
        if (name == "pow") { require(2); return power(args[0], args[1]); }
        if (name == "sqrt") { require(1); return square_root(args[0]); }
        if (name == "round") { require(1); return rounded(args[0]); }
        if (name == "sin" || name == "син") {
            require(1); return number(std::sin(number_value(args[0])));
        }
        if (name == "cos" || name == "кос") {
            require(1); return number(std::cos(number_value(args[0])));
        }
        if (name == "tan" || name == "тан") {
            require(1); return number(std::tan(number_value(args[0])));
        }
        if (name == "log" || name == "лог") {
            require(1);
            const double input = number_value(args[0]);
            if (input <= 0.0)
                type_error("Логарифм визначений лише для додатних чисел");
            return number(std::log(input));
        }
        if (name == "exp" || name == "експонента") {
            require(1); return number(std::exp(number_value(args[0])));
        }
        if (name == "ціла_частина") {
            require(1); return number(std::trunc(number_value(args[0])));
        }
        if (name == "знак_числа") {
            require(1);
            const double value = number_value(args[0]);
            return number(value < 0.0 ? -1.0 : (value > 0.0 ? 1.0 : 0.0));
        }
        if (name == "мінімум" || name == "максимум" ||
            name == "min" || name == "max") {
            if (args.empty()) type_error("Функція мінімум/максимум очікує хоча б один аргумент");
            double result = number_value(args.front());
            for (std::size_t i = 1; i < args.size(); ++i) {
                const double value = number_value(args[i]);
                result = (name == "мінімум" || name == "min")
                    ? std::min(result, value) : std::max(result, value);
            }
            return number(result);
        }
        if (name == "обмежити") {
            require(3);
            const double value = number_value(args[0]);
            const double low = number_value(args[1]);
            const double high = number_value(args[2]);
            if (low > high) type_error("Мінімум не може бути більшим за максимум");
            return number(std::max(low, std::min(value, high)));
        }
        if (name == "перший") { require(1); return first(args[0]); }
        if (name == "останній") { require(1); return last(args[0]); }
        if (name == "перший_або" || name == "останній_або") {
            require(2);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value) type_error("Функція очікує список");
            if ((*list_value)->empty()) return args[1];
            return name == "перший_або" ? (*list_value)->front() : (*list_value)->back();
        }
        if (name == "елемент_або") {
            require(3);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value) type_error("Функція елемент_або очікує список");
            const double raw = number_value(args[1]);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
                type_error("Індекс має бути цілим числом");
            const double size = static_cast<double>((*list_value)->size());
            const double adjusted = raw < 0.0 ? raw + size : raw;
            if (adjusted < 0.0 || adjusted >= size) return args[2];
            return (*list_value)->at(static_cast<std::size_t>(adjusted));
        }
        if (name == "зріз") {
            require(3);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value) type_error("Функція зріз очікує список");
            const double size = static_cast<double>((*list_value)->size());
            auto boundary = [&](const ValueRef& value) -> std::size_t {
                const double raw = number_value(value);
                if (!std::isfinite(raw) || std::floor(raw) != raw)
                    type_error("Індекс має бути цілим числом");
                const double adjusted = raw < 0.0 ? raw + size : raw;
                return static_cast<std::size_t>(std::max(0.0, std::min(adjusted, size)));
            };
            const std::size_t begin = boundary(args[1]);
            const std::size_t end = std::max(begin, boundary(args[2]));
            std::vector<ValueRef> result;
            result.insert(result.end(), (*list_value)->begin() + static_cast<std::ptrdiff_t>(begin),
                          (*list_value)->begin() + static_cast<std::ptrdiff_t>(end));
            return make_list(result);
        }
        if (name == "видалити_за_індексом") {
            require(2);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value) type_error("Функція видалити_за_індексом очікує список");
            const double raw = number_value(args[1]);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
                type_error("Індекс має бути цілим числом");
            const double size = static_cast<double>((*list_value)->size());
            const double adjusted = raw < 0.0 ? raw + size : raw;
            if (adjusted < 0.0 || adjusted >= size)
                type_error("Індекс списку поза межами");
            const auto position = static_cast<std::size_t>(adjusted);
            ValueRef removed = (*list_value)->at(position);
            (*list_value)->erase((*list_value)->begin() + static_cast<std::ptrdiff_t>(position));
            return removed;
        }
        if (name == "додати_до_списку" || name == "додати") {
            require(2);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value) type_error("Функція додати очікує список");
            if (!context_.check_collection_size((*list_value)->size() + 1))
                type_error("Перевищено максимальну кількість елементів колекції");
            (*list_value)->push_back(args[1]);
            return args[0];
        }
        if (name == "вставити_за_індексом") {
            require(3);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value) type_error("Функція вставити_за_індексом очікує список");
            const double raw = number_value(args[1]);
            if (!std::isfinite(raw) || std::floor(raw) != raw)
                type_error("Індекс вставки має бути цілим числом");
            if (!context_.check_collection_size((*list_value)->size() + 1))
                type_error("Перевищено максимальну кількість елементів колекції");
            const double size = static_cast<double>((*list_value)->size());
            const double position = raw < 0.0
                ? (raw <= -size ? 0.0 : size + raw)
                : (raw >= size ? size : raw);
            (*list_value)->insert((*list_value)->begin() + static_cast<std::ptrdiff_t>(position), args[2]);
            return args[0];
        }
        if (name == "видалити_останній") {
            require(1);
            const auto* list_value = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list_value || (*list_value)->empty())
                type_error("Не можна видалити елемент із порожнього списку");
            ValueRef removed = (*list_value)->back();
            (*list_value)->pop_back();
            return removed;
        }
        if (name == "очистити") {
            require(1);
            if (args[0]) {
                if (const auto* list_value = std::get_if<ArrayRef>(&args[0]->data)) {
                    (*list_value)->clear(); return args[0];
                }
                if (const auto* dict_value = std::get_if<DictRef>(&args[0]->data)) {
                    (*dict_value)->clear(); return args[0];
                }
            }
            type_error("Функція очистити очікує список або словник");
        }
        if (name == "містить") {
            require(2);
            if (args[0]) {
                if (const auto* list_value = std::get_if<ArrayRef>(&args[0]->data)) {
                    for (const auto& item : **list_value)
                        if (equal(item, args[1])) return boolean(true);
                    return boolean(false);
                }
                if (const auto* dict_value = std::get_if<DictRef>(&args[0]->data)) {
                    const auto* key = args[1] ? std::get_if<std::string>(&args[1]->data) : nullptr;
                    if (!key) type_error("Ключ словника має бути текстом");
                    return boolean((*dict_value)->find(*key) != (*dict_value)->end());
                }
                if (const auto* text_value = std::get_if<std::string>(&args[0]->data)) {
                    const auto* fragment = args[1] ? std::get_if<std::string>(&args[1]->data) : nullptr;
                    if (!fragment) type_error("Пошук у тексті очікує текст");
                    return boolean(text_value->find(*fragment) != std::string::npos);
                }
            }
            type_error("Функція містить очікує текст, список або словник");
        }
        if (name == "починається_з" || name == "закінчується_на" ||
            name == "містить_текст" || name == "позиція" ||
            name == "замінити" || name == "замінити_текст") {
            require((name == "замінити" || name == "замінити_текст") ? 3 : 2);
            auto text_argument = [&](std::size_t index) -> const std::string& {
                if (!args[index]) type_error("Порожнє текстове значення");
                const auto* value = std::get_if<std::string>(&args[index]->data);
                if (!value) type_error("Очікувалося текстове значення");
                return *value;
            };
            const std::string& input = text_argument(0);
            const std::string& fragment = text_argument(1);
            if (name == "починається_з")
                return boolean(input.rfind(fragment, 0) == 0);
            if (name == "закінчується_на")
                return boolean(fragment.size() <= input.size() &&
                    input.compare(input.size() - fragment.size(), fragment.size(), fragment) == 0);
            if (name == "містить_текст")
                return boolean(input.find(fragment) != std::string::npos);
            if (name == "позиція") {
                const std::size_t found = input.find(fragment);
                if (found == std::string::npos) return number(-1);
                std::size_t codepoints = 0;
                for (std::size_t offset = 0; offset < found;) {
                    offset += utf8_width(input, offset);
                    ++codepoints;
                }
                return number(static_cast<double>(codepoints));
            }
            const std::string& replacement = text_argument(2);
            if (fragment.empty()) return text(input);
            std::string output = input;
            std::size_t offset = 0;
            while ((offset = output.find(fragment, offset)) != std::string::npos) {
                output.replace(offset, fragment.size(), replacement);
                offset += replacement.size();
            }
            return text(std::move(output));
        }
        if (name == "склеїти_текст") {
            require(2);
            if (!args[0]) type_error("Порожній роздільник");
            const auto* separator = std::get_if<std::string>(&args[0]->data);
            if (!separator) type_error("Роздільник має бути текстом");
            if (!args[1]) type_error("Порожнє посилання на список");
            const auto* items = std::get_if<ArrayRef>(&args[1]->data);
            if (!items || !*items) type_error("Другий аргумент має бути списком");
            std::string output;
            for (std::size_t i = 0; i < (*items)->size(); ++i) {
                if (i) output += *separator;
                const ValueRef& item = (*items)->at(i);
                const auto* text_item = item ? std::get_if<std::string>(&item->data) : nullptr;
                if (!text_item) type_error("Склеїти текст можна лише зі списку текстових значень");
                output += *text_item;
            }
            return text(std::move(output));
        }
        if (name == "повторити_текст" || name == "розділити") {
            require(2);
            if (!args[0] || !args[1]) type_error("Порожній аргумент текстової функції");
            const auto* input = std::get_if<std::string>(&args[0]->data);
            if (!input) type_error("Функція очікує текст першим аргументом");
            const auto* second_text = std::get_if<std::string>(&args[1]->data);
            if (name == "розділити") {
                if (!second_text) type_error("Роздільник має бути текстом");
                std::vector<ValueRef> parts;
                if (second_text->empty()) {
                    for (std::size_t offset = 0; offset < input->size();) {
                        const std::size_t width = utf8_width(*input, offset);
                        parts.push_back(text(input->substr(offset, width)));
                        offset += width;
                    }
                } else {
                    std::size_t start = 0;
                    std::size_t found = 0;
                    while ((found = input->find(*second_text, start)) != std::string::npos) {
                        parts.push_back(text(input->substr(start, found - start)));
                        start = found + second_text->size();
                    }
                    parts.push_back(text(input->substr(start)));
                }
                return make_list(parts);
            }
            const double count = number_value(args[1]);
            if (!std::isfinite(count) || count < 0.0 || std::floor(count) != count ||
                count > 100000.0)
                type_error("Кількість повторень має бути цілим числом від 0 до 100000");
            std::string output;
            const std::size_t repetitions = static_cast<std::size_t>(count);
            if (repetitions && input->size() > output.max_size() / repetitions)
                type_error("Результат повторення тексту завеликий");
            output.reserve(input->size() * repetitions);
            for (std::size_t i = 0; i < repetitions; ++i) output += *input;
            return text(std::move(output));
        }
        if (name == "мінімум" || name == "максимум" ||
            name == "min" || name == "max") {
            if (args.empty()) type_error("Функція очікує щонайменше один аргумент");
            double result = number_value(args.front());
            for (std::size_t i = 1; i < args.size(); ++i) {
                const double current = number_value(args[i]);
                result = (name == "мінімум" || name == "min")
                    ? std::min(result, current) : std::max(result, current);
            }
            return number(result);
        }
        if (name == "обмежити") {
            require(3);
            const double value = number_value(args[0]);
            const double lower = number_value(args[1]);
            const double upper = number_value(args[2]);
            if (lower > upper) type_error("Мінімальна межа не може перевищувати максимальну");
            return number(std::max(lower, std::min(value, upper)));
        }
        if (name == "ціла_частина") {
            require(1); return number(std::trunc(number_value(args[0])));
        }
        if (name == "знак_числа") {
            require(1);
            const double value = number_value(args[0]);
            return number(value > 0.0 ? 1.0 : (value < 0.0 ? -1.0 : 0.0));
        }
        if (name == "син" || name == "sin" || name == "кос" || name == "cos" ||
            name == "тан" || name == "tan" || name == "лог" || name == "log" ||
            name == "експонента" || name == "exp") {
            require(1);
            const double value = number_value(args[0]);
            if (name == "син" || name == "sin") return number(std::sin(value));
            if (name == "кос" || name == "cos") return number(std::cos(value));
            if (name == "тан" || name == "tan") return number(std::tan(value));
            if (name == "лог" || name == "log") {
                if (value <= 0.0) type_error("Логарифм визначений лише для додатних чисел");
                return number(std::log(value));
            }
            return number(std::exp(value));
        }
        if (name == "абсолютне" || name == "абс" || name == "abs") { require(1); return absolute(args[0]); }
        if (name == "степінь" || name == "pow") { require(2); return power(args[0], args[1]); }
        if (name == "корінь" || name == "sqrt") { require(1); return square_root(args[0]); }
        if (name == "текст" || name == "str") { require(1); return to_text(args[0]); }
        if (name == "u32" || name == "uint32") {
            require(1);
            if (const auto* existing = std::get_if<volia::runtime::U32>(&args[0]->data))
                return u32(*existing);
            const auto* source = std::get_if<double>(&args[0]->data);
            if (!source) type_error("u32() очікує число або значення u32");
            const auto converted = volia::runtime::U32::from_number(*source);
            if (!converted)
                type_error("Значення u32 має бути цілим числом від 0 до 4294967295");
            return u32(*converted);
        }
        if (name == "u32_обертати_праворуч" || name == "u32_обертати_ліворуч") {
            require(2);
            const auto* value = args[0] ? std::get_if<volia::runtime::U32>(&args[0]->data) : nullptr;
            const auto* count = args[1] ? std::get_if<volia::runtime::U32>(&args[1]->data) : nullptr;
            if (!value || !count) type_error("Обертання u32 очікує два аргументи u32");
            return u32(name == "u32_обертати_праворуч"
                ? value->rotate_right(count->value)
                : value->rotate_left(count->value));
        }
        if (name == "буфер_зчитати_текст") {
            require(3);
            const auto* buffer = args[0] ? std::get_if<ByteBufferRef>(&args[0]->data) : nullptr;
            if (!buffer || !*buffer) type_error("Очікується байтовий буфер");
            auto read_index = [&](const ValueRef& value) -> std::size_t {
                const auto* number_value = value ? std::get_if<double>(&value->data) : nullptr;
                if (!number_value || !std::isfinite(*number_value) || *number_value < 0.0 ||
                    std::floor(*number_value) != *number_value ||
                    *number_value >= static_cast<double>(std::numeric_limits<std::size_t>::max()))
                    type_error("Зміщення та довжина мають бути невід'ємними цілими числами");
                return static_cast<std::size_t>(*number_value);
            };
            const std::size_t offset = read_index(args[1]);
            const std::size_t count = read_index(args[2]);
            if (count > volia::runtime::ByteBuffer::maximum_size)
                type_error("Завеликий текстовий діапазон");
            if (count > context_.limits.max_single_allocation)
                type_error("Текстовий діапазон перевищує ліміт одного виділення пам'яті");
            std::string output(count, '\\0');
            if (!(*buffer)->copy_range_to(reinterpret_cast<std::uint8_t*>(output.data()), offset, count))
                type_error(context_.error.message);
            if (!volia::runtime::is_strict_utf8(output))
                type_error("Діапазон буфера не є коректним UTF-8");
            return string(std::move(output));
        }
        if (name == "байтовий_буфер") {
            require(0);
            return allocate<RuntimeValue>(allocate<volia::runtime::ByteBuffer>(context_));
        }
        if (name == "буфер_додати_байт" || name == "буфер_зчитати" ||
            name == "буфер_записати" || name == "буфер_додати_текст" ||
            name == "буфер_розмір") {
            const std::size_t expected = name == "буфер_додати_байт" || name == "буфер_записати" ? 3 :
                (name == "буфер_зчитати" || name == "буфер_додати_текст" ? 2 : 1);
            require(expected);
            const auto* buffer = args[0] ? std::get_if<ByteBufferRef>(&args[0]->data) : nullptr;
            if (!buffer || !*buffer) type_error("Очікується байтовий буфер");
            if (name == "буфер_розмір") return number(static_cast<double>((*buffer)->size()));
            if (name == "буфер_додати_байт") {
                const auto* byte = args[1] ? std::get_if<volia::runtime::U32>(&args[1]->data) : nullptr;
                if (!byte || byte->value > 255u) type_error("Байт має бути u32 у діапазоні 0..255");
                if (!(*buffer)->append(static_cast<std::uint8_t>(byte->value))) type_error(context_.error.message);
                return args[0];
            }
            if (name == "буфер_додати_текст") {
                const auto* value = args[1] ? std::get_if<std::string>(&args[1]->data) : nullptr;
                if (!value || !volia::runtime::is_strict_utf8(*value)) type_error("Очікується коректний UTF-8 текст");
                if (!(*buffer)->append(reinterpret_cast<const std::uint8_t*>(value->data()), value->size()))
                    type_error(context_.error.message);
                return args[0];
            }
            const auto* index_value = args[1] ? std::get_if<double>(&args[1]->data) : nullptr;
            if (!index_value || !std::isfinite(*index_value) || *index_value < 0.0 ||
                std::floor(*index_value) != *index_value ||
                *index_value >= static_cast<double>(std::numeric_limits<std::size_t>::max()))
                type_error("Індекс має бути невід'ємним цілим числом");
            const auto index = static_cast<std::size_t>(*index_value);
            if (name == "буфер_зчитати") {
                std::uint8_t value = 0;
                if (!(*buffer)->read(index, value)) type_error(context_.error.message);
                return u32(volia::runtime::U32{value});
            }
            const auto* byte = args[2] ? std::get_if<volia::runtime::U32>(&args[2]->data) : nullptr;
            if (!byte || byte->value > 255u) type_error("Байт має бути u32 у діапазоні 0..255");
            if (!(*buffer)->write(index, static_cast<std::uint8_t>(byte->value))) type_error(context_.error.message);
            return args[0];
        }
        if (name == "utf8_байти") {
            require(1);
            const auto* source = args[0] ? std::get_if<std::string>(&args[0]->data) : nullptr;
            if (!source) type_error("utf8_байти() очікує текст");
            if (!volia::runtime::is_strict_utf8(*source))
                type_error("Текст містить некоректну послідовність UTF-8");
            if (!context_.check_collection_size(source->size()))
                type_error("UTF-8 послідовність перевищує ліміт списку");
            auto result = allocate<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(context_));
            for (const unsigned char byte : *source)
                result->push_back(u32(volia::runtime::U32{byte}));
            return allocate<RuntimeValue>(std::move(result));
        }
        if (name == "текст_з_utf8_байтів") {
            require(1);
            const auto* source = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!source || !*source) type_error("Очікується список байтів");
            if (!context_.check_collection_size((*source)->size()))
                type_error("UTF-8 послідовність перевищує ліміт тексту");
            std::string decoded;
            decoded.reserve((*source)->size());
            for (const auto& item : **source) {
                const auto* byte = std::get_if<volia::runtime::U32>(&item->data);
                if (!byte || byte->value > 255u)
                    type_error("Кожен елемент має бути u32 у діапазоні 0..255");
                decoded.push_back(static_cast<char>(byte->value));
            }
            if (!volia::runtime::is_strict_utf8(decoded))
                type_error("Байтовий список не є коректним UTF-8");
            return text(std::move(decoded));
        }
        if (name == "байти_з_u32") {
            require(1);
            const auto* source = args[0] ? std::get_if<volia::runtime::U32>(&args[0]->data) : nullptr;
            if (!source) type_error("байти_з_u32() очікує u32");
            const auto bytes = source->to_big_endian();
            auto result = allocate<ArrayStorage>(volia::runtime::ContextAllocator<ValueRef>(context_));
            for (const auto byte : bytes) result->push_back(u32(volia::runtime::U32{byte}));
            return allocate<RuntimeValue>(std::move(result));
        }
        if (name == "u32_з_байтів") {
            require(1);
            const auto* source = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!source || !*source || (*source)->size() != 4)
                type_error("u32_з_байтів() очікує список рівно з 4 байтів");
            std::array<std::uint8_t, 4> bytes{};
            for (std::size_t i = 0; i < 4; ++i) {
                const auto* item = std::get_if<volia::runtime::U32>(&(**source)[i]->data);
                if (!item || item->value > 255u)
                    type_error("Кожен елемент має бути u32 у діапазоні 0..255");
                bytes[i] = static_cast<std::uint8_t>(item->value);
            }
            return u32(volia::runtime::U32::from_big_endian(bytes));
        }
        if (name == "байт_додати") {
            require(2);
            const auto* list = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            const auto* byte = args[1] ? std::get_if<volia::runtime::U32>(&args[1]->data) : nullptr;
            if (!list || !*list) type_error("Перший аргумент має бути списком");
            if (!byte || byte->value > 255u) type_error("Байт має бути u32 у діапазоні 0..255");
            if (!context_.check_collection_size((*list)->size() + 1))
                type_error("Перевищено максимальну кількість елементів колекції");
            (*list)->push_back(u32(*byte));
            return args[0];
        }
        if (name == "байт_зчитати" || name == "байт_записати") {
            require(name == "байт_зчитати" ? 2 : 3);
            const auto* list = args[0] ? std::get_if<ArrayRef>(&args[0]->data) : nullptr;
            if (!list || !*list) type_error("Перший аргумент має бути списком");
            const double raw = number_value(args[1]);
            if (!std::isfinite(raw) || std::floor(raw) != raw || raw < 0.0 ||
                raw >= static_cast<double>((*list)->size()))
                type_error("Індекс байта поза межами");
            const auto index = static_cast<std::size_t>(raw);
            if (name == "байт_зчитати") {
                const auto* byte = std::get_if<volia::runtime::U32>(&(**list)[index]->data);
                if (!byte || byte->value > 255u) type_error("Елемент не є байтом 0..255");
                return u32(*byte);
            }
            const auto* byte = args[2] ? std::get_if<volia::runtime::U32>(&args[2]->data) : nullptr;
            if (!byte || byte->value > 255u) type_error("Байт має бути u32 у діапазоні 0..255");
            (**list)[index] = u32(*byte);
            return args[0];
        }
        if (name == "число" || name == "число_з") { require(1); return to_number(args[0]); }
        if (name == "обрізати") { require(1); return trim(args[0]); }
        if (name == "відсортувати") { require(1); return sorted(args[0]); }
        if (name == "обернути_список") { require(1); return reversed(args[0]); }
        if (name == "сума") { require(1); return sum(args[0]); }
        if (name == "середнє") { require(1); return average(args[0]); }
        if (name == "округлити" || name == "round") { require(1); return rounded(args[0]); }
        if (name == "підлога" || name == "floor") { require(1); return floor_value(args[0]); }
        if (name == "стеля" || name == "ceil") { require(1); return ceil_value(args[0]); }
        if (name == "помилка_файлу") {
            require(0); return text(last_fs_error_);
        }
        if (name == "прочитати_файл" || name == "записати_файл" ||
            name == "дописати_файл" || name == "файл_існує") {
            require((name == "прочитати_файл" || name == "файл_існує") ? 1 : 2);
            const ValueRef path_value = to_text(args[0]);
            const auto* path_text = std::get_if<std::string>(&path_value->data);
            const std::filesystem::path path = std::filesystem::u8path(*path_text);
            if (name == "файл_існує") {
                std::error_code ec;
                const bool exists = std::filesystem::exists(path, ec);
                last_fs_error_ = ec ? ec.message() : std::string();
                return boolean(exists && !ec);
            }
            if (name == "прочитати_файл") {
                std::ifstream file(path, std::ios::binary);
                if (!file) {
                    last_fs_error_ = "Не вдалося прочитати файл: " + *path_text;
                    type_error("Не вдалося прочитати файл");
                }
                std::ostringstream buffer;
                buffer << file.rdbuf();
                if (file.bad()) {
                    last_fs_error_ = "Помилка читання файлу: " + *path_text;
                    type_error("Помилка читання файлу");
                }
                last_fs_error_.clear();
                return text(buffer.str());
            }
            const ValueRef contents = to_text(args[1]);
            const auto* content_text = std::get_if<std::string>(&contents->data);
            const auto mode = name == "записати_файл"
                ? (std::ios::out | std::ios::binary | std::ios::trunc)
                : (std::ios::out | std::ios::binary | std::ios::app);
            std::ofstream file(path, mode);
            if (!file) {
                last_fs_error_ = "Не вдалося відкрити файл для запису: " + *path_text;
                type_error("Не вдалося відкрити файл для запису");
            }
            file.write(content_text->data(), static_cast<std::streamsize>(content_text->size()));
            file.close();
            if (!file) {
                last_fs_error_ = "Помилка запису файлу: " + *path_text;
                type_error("Помилка запису файлу");
            }
            last_fs_error_.clear();
            return boolean(true);
        }
        if (name == "створити_папку" || name == "видалити" ||
            name == "список_папки" || name == "інформація_файлу") {
            require(1);
            const ValueRef path_value = to_text(args[0]);
            const auto* path_text = std::get_if<std::string>(&path_value->data);
            const std::filesystem::path path = std::filesystem::u8path(*path_text);
            std::error_code ec;
            if (name == "створити_папку") {
                std::filesystem::create_directories(path, ec);
                bool ok = !ec;
                if (ok) {
                    const bool is_directory = std::filesystem::is_directory(path, ec);
                    ok = is_directory && !ec;
                }
                last_fs_error_ = ec ? ec.message() :
                    (ok ? std::string() : "Шлях не є папкою: " + *path_text);
                return boolean(ok);
            }
            if (name == "видалити") {
                std::filesystem::remove_all(path, ec);
                const bool ok = !ec;
                last_fs_error_ = ec ? ec.message() : std::string();
                return boolean(ok);
            }
            if (name == "список_папки") {
                std::vector<ValueRef> entries;
                const bool is_directory = std::filesystem::is_directory(path, ec);
                if (ec) {
                    last_fs_error_ = "Не вдалося перевірити папку '" + *path_text +
                        "': " + ec.message();
                } else if (!is_directory) {
                    last_fs_error_ = "Шлях не є папкою: " + *path_text;
                } else {
                    for (std::filesystem::directory_iterator it(path, ec), end;
                         !ec && it != end; it.increment(ec))
                        entries.push_back(text(it->path().filename().u8string()));
                    last_fs_error_ = ec ? "Помилка читання папки '" + *path_text +
                        "': " + ec.message() : std::string();
                }
                return make_list(entries);
            }
            const bool exists = std::filesystem::exists(path, ec);
            bool is_directory = false;
            std::uintmax_t size = 0;
            double stamp = 0;
            if (ec) {
                last_fs_error_ = "Не вдалося отримати відомості про шлях '" +
                    *path_text + "': " + ec.message();
            } else if (exists) {
                is_directory = std::filesystem::is_directory(path, ec);
                if (ec) {
                    last_fs_error_ = "Не вдалося визначити тип шляху '" +
                        *path_text + "': " + ec.message();
                } else {
                    if (!is_directory) {
                        size = std::filesystem::file_size(path, ec);
                        if (ec) {
                            last_fs_error_ = "Не вдалося отримати розмір '" +
                                *path_text + "': " + ec.message();
                            size = 0;
                        }
                    }
                    if (!ec) {
                        const auto modified = std::filesystem::last_write_time(path, ec);
                        if (!ec) {
                            stamp = static_cast<double>(modified.time_since_epoch().count());
                            last_fs_error_.clear();
                        } else {
                            last_fs_error_ = "Не вдалося отримати час зміни '" +
                                *path_text + "': " + ec.message();
                        }
                    }
                }
            } else {
                last_fs_error_.clear();
            }
            return make_list(std::vector<ValueRef>{
                boolean(exists), boolean(is_directory),
                number(static_cast<double>(size)), number(stamp)});
        }
        if (name == "перейменувати" || name == "копіювати" || name == "перемістити") {
            require(2);
            const ValueRef from_value = to_text(args[0]);
            const ValueRef to_value = to_text(args[1]);
            const auto* from_text = std::get_if<std::string>(&from_value->data);
            const auto* to_text_value = std::get_if<std::string>(&to_value->data);
            const auto from = std::filesystem::u8path(*from_text);
            const auto to = std::filesystem::u8path(*to_text_value);
            std::error_code ec;
            if (name == "перейменувати") {
                std::filesystem::rename(from, to, ec);
            } else if (name == "копіювати") {
                std::filesystem::copy(from, to,
                    std::filesystem::copy_options::recursive |
                    std::filesystem::copy_options::overwrite_existing, ec);
            } else {
                std::filesystem::rename(from, to, ec);
                if (ec) {
                    ec.clear();
                    std::filesystem::copy(from, to,
                        std::filesystem::copy_options::recursive |
                        std::filesystem::copy_options::overwrite_existing, ec);
                    if (!ec) std::filesystem::remove_all(from, ec);
                }
            }
            last_fs_error_ = ec ? ec.message() : std::string();
            return boolean(!ec);
        }
        type_error("Невідома або ще не реалізована вбудована функція native codegen");
    }

    ArrayRef snapshot(const ValueRef& value) {
        if (!value) type_error("Порожнє посилання на значення Волі");
        auto result = allocate<ArrayStorage>(
            volia::runtime::ContextAllocator<ValueRef>(context_));
        if (const auto* list_value = std::get_if<ArrayRef>(&value->data)) {
            result->insert(result->end(), (*list_value)->begin(), (*list_value)->end());
            return result;
        }
        if (const auto* dictionary_value = std::get_if<DictRef>(&value->data)) {
            for (const auto& entry : **dictionary_value)
                result->push_back(text(entry.first));
            return result;
        }
        if (const auto* text_value = std::get_if<std::string>(&value->data)) {
            const std::string& source = *text_value;
            for (std::size_t offset = 0; offset < source.size();) {
                const std::size_t count = utf8_width(source, offset);
                result->push_back(text(source.substr(offset, count)));
                offset += count;
                if (result->size() > context_.limits.max_collection_items)
                    type_error("Перевищено максимальну кількість елементів колекції");
            }
            return result;
        }
        type_error("Ітерація підтримує список, словник або текст");
    }

    void print(const ValueRef& value, std::ostream& out) const {
        if (!value || std::holds_alternative<std::monostate>(value->data)) {
            out << "null";
        } else if (const auto* p = std::get_if<double>(&value->data)) {
            // Match interpreter display precision (15 significant digits). / Узгодити точність відображення з інтерпретатором (15 значущих цифр).
            out << std::setprecision(15) << *p;
        } else if (const auto* p = std::get_if<volia::runtime::U32>(&value->data)) {
            out << p->value;
        } else if (const auto* p = std::get_if<bool>(&value->data)) {
            out << (*p ? "true" : "false");
        } else if (const auto* p = std::get_if<std::string>(&value->data)) {
            out << *p;
        } else if (const auto* p = std::get_if<ArrayRef>(&value->data)) {
            out << '[';
            for (std::size_t i = 0; i < (*p)->size(); ++i) {
                if (i) out << ", ";
                print((*p)->at(i), out);
            }
            out << ']';
        } else if (const auto* p = std::get_if<DictRef>(&value->data)) {
            out << '{';
            bool first = true;
            for (const auto& entry : **p) {
                if (!first) out << ", ";
                first = false;
                out << entry.first << ": ";
                print(entry.second, out);
            }
            out << '}';
        } else if (const auto* p = std::get_if<ObjectRef>(&value->data)) {
            if (*p) out << "<об'єкт " << (*p)->class_name << '>';
            else out << "<порожній об'єкт>";
        } else {
            type_error("Цей тип значення ще не підтримує друк у native codegen API");
        }
    }
};

} // namespace volia::native_codegen
