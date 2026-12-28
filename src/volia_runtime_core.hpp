#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace volia::runtime {

// Strict UTF-8 validation: rejects overlong forms, surrogate code points,
// invalid continuation bytes, truncated sequences, and values above U+10FFFF.
inline bool is_strict_utf8(const std::string& text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    const std::size_t size = text.size();
    std::size_t i = 0;
    while (i < size) {
        const unsigned char lead = bytes[i++];
        if (lead <= 0x7Fu) continue;
        if (lead >= 0xC2u && lead <= 0xDFu) {
            if (i >= size || (bytes[i++] & 0xC0u) != 0x80u) return false;
            continue;
        }
        if (lead >= 0xE0u && lead <= 0xEFu) {
            if (i + 1 >= size) return false;
            const unsigned char b1 = bytes[i++];
            const unsigned char b2 = bytes[i++];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (lead == 0xE0u && b1 < 0xA0u) return false;
            if (lead == 0xEDu && b1 >= 0xA0u) return false;
            continue;
        }
        if (lead >= 0xF0u && lead <= 0xF4u) {
            if (i + 2 >= size) return false;
            const unsigned char b1 = bytes[i++];
            const unsigned char b2 = bytes[i++];
            const unsigned char b3 = bytes[i++];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u ||
                (b3 & 0xC0u) != 0x80u) return false;
            if (lead == 0xF0u && b1 < 0x90u) return false;
            if (lead == 0xF4u && b1 > 0x8Fu) return false;
            continue;
        }
        return false;
    }
    return true;
}


enum class Status : std::uint32_t {
    ok = 0,
    out_of_memory,
    allocation_limit,
    invalid_argument,
    execution_limit,
    call_depth_limit,
    collection_limit
};

struct Error {
    Status status = Status::ok;
    const char* code = "";
    const char* message = "";
};

struct Limits {
    std::size_t max_live_bytes = 256u * 1024u * 1024u;
    std::size_t max_single_allocation = 64u * 1024u * 1024u;
    std::size_t max_collection_items = 100000u;
    std::size_t max_executed_nodes = 1000000u;
    std::size_t max_call_depth = 256u;
    std::size_t max_loop_iterations = 100000u;
};

// Per-program state. It contains no global mutable state, so independent / Стан окремої програми не містить глобального змінюваного стану, тому незалежні
// Volia programs and concurrent runtime instances do not share counters/errors. / програми Volia та паралельні екземпляри runtime не ділять лічильники й помилки.
struct Context {
    Limits limits{};
    Error error{};
    std::size_t live_bytes = 0;
    std::size_t peak_live_bytes = 0;
    std::size_t executed_nodes = 0;
    std::size_t call_depth = 0;

    void clear_error() noexcept { error = {}; }

    bool fail(Status status, const char* code, const char* message) noexcept {
        if (error.status == Status::ok) error = {status, code, message};
        return false;
    }

    bool tick_node() noexcept {
        if (executed_nodes >= limits.max_executed_nodes)
            return fail(Status::execution_limit, "VOLIA_EXECUTION_LIMIT",
                        "Перевищено загальний ліміт виконання | English: The total execution limit has been exceeded.");
        ++executed_nodes;
        return true;
    }

    bool enter_call() noexcept {
        if (call_depth >= limits.max_call_depth)
            return fail(Status::call_depth_limit, "VOLIA_CALL_DEPTH_LIMIT",
                        "Перевищено максимальну глибину викликів | English: The maximum call depth has been exceeded.");
        ++call_depth;
        return true;
    }

    void leave_call() noexcept {
        if (call_depth) --call_depth;
    }

    bool check_collection_size(std::size_t count) noexcept {
        return count <= limits.max_collection_items ||
            fail(Status::collection_limit, "VOLIA_COLLECTION_LIMIT",
                 "Перевищено максимальну кількість елементів колекції | English: The maximum collection element count has been exceeded.");
    }
};

struct AllocationHeader {
    std::size_t size;
    std::uint64_t marker;
};
constexpr std::uint64_t allocation_marker = UINT64_C(0x564F4C49414D454D);

inline void* allocate(Context& context, std::size_t size) noexcept {
    if (size == 0) size = 1;
    if (size > context.limits.max_single_allocation)
        return context.fail(Status::allocation_limit, "VOLIA_ALLOCATION_LIMIT",
                            "Запит пам'яті перевищує ліміт одного виділення | English: The requested memory exceeds the single-allocation limit."), nullptr;
    if (size > std::numeric_limits<std::size_t>::max() - sizeof(AllocationHeader))
        return context.fail(Status::allocation_limit, "VOLIA_ALLOCATION_OVERFLOW",
                            "Переповнення розміру виділення пам'яті | English: Memory allocation size overflow."), nullptr;
    if (context.live_bytes > context.limits.max_live_bytes ||
        size > context.limits.max_live_bytes - context.live_bytes)
        return context.fail(Status::allocation_limit, "VOLIA_MEMORY_LIMIT",
                            "Перевищено ліміт пам'яті програми | English: The program memory limit has been exceeded."), nullptr;
    auto* header = static_cast<AllocationHeader*>(
        std::malloc(sizeof(AllocationHeader) + size));
    if (!header)
        return context.fail(Status::out_of_memory, "VOLIA_OUT_OF_MEMORY",
                            "Не вдалося виділити пам'ять | English: Memory allocation failed."), nullptr;
    header->size = size;
    header->marker = allocation_marker;
    context.live_bytes += size;
    if (context.live_bytes > context.peak_live_bytes)
        context.peak_live_bytes = context.live_bytes;
    return header + 1;
}

inline void deallocate(Context& context, void* pointer) noexcept {
    if (!pointer) return;
    auto* header = static_cast<AllocationHeader*>(pointer) - 1;
    if (header->marker != allocation_marker) {
        context.fail(Status::invalid_argument, "VOLIA_INVALID_ALLOCATION",
                     "Спроба звільнити пам'ять, не виділену runtime Волі | English: Attempted to free memory not allocated by the Volia runtime.");
        return;
    }
    const std::size_t size = header->size;
    header->marker = 0;
    context.live_bytes = size <= context.live_bytes ? context.live_bytes - size : 0;
    std::free(header);
}

inline void* reallocate(Context& context, void* pointer, std::size_t new_size) noexcept {
    if (!pointer) return allocate(context, new_size);
    if (new_size == 0) {
        deallocate(context, pointer);
        return nullptr;
    }
    auto* old_header = static_cast<AllocationHeader*>(pointer) - 1;
    if (old_header->marker != allocation_marker) {
        context.fail(Status::invalid_argument, "VOLIA_INVALID_ALLOCATION",
                     "Спроба змінити розмір пам'яті, не виділеної runtime Волі | English: Attempted to resize memory not allocated by the Volia runtime.");
        return nullptr;
    }
    const std::size_t old_size = old_header->size;
    if (new_size > context.limits.max_single_allocation) {
        context.fail(Status::allocation_limit, "VOLIA_ALLOCATION_LIMIT",
                     "Запит пам'яті перевищує ліміт одного виділення | English: The requested memory exceeds the single-allocation limit.");
        return nullptr;
    }
    const std::size_t base_live = context.live_bytes - old_size;
    if (base_live > context.limits.max_live_bytes ||
        new_size > context.limits.max_live_bytes - base_live) {
        context.fail(Status::allocation_limit, "VOLIA_MEMORY_LIMIT",
                     "Перевищено ліміт пам'яті програми | English: The program memory limit has been exceeded.");
        return nullptr;
    }
    if (new_size > std::numeric_limits<std::size_t>::max() - sizeof(AllocationHeader)) {
        context.fail(Status::allocation_limit, "VOLIA_ALLOCATION_OVERFLOW",
                     "Переповнення розміру виділення пам'яті | English: Memory allocation size overflow.");
        return nullptr;
    }
    auto* new_header = static_cast<AllocationHeader*>(
        std::realloc(old_header, sizeof(AllocationHeader) + new_size));
    if (!new_header) {
        context.fail(Status::out_of_memory, "VOLIA_OUT_OF_MEMORY",
                     "Не вдалося змінити розмір виділеної пам'яті | English: Failed to resize allocated memory.");
        return nullptr;
    }
    new_header->size = new_size;
    new_header->marker = allocation_marker;
    context.live_bytes = base_live + new_size;
    if (context.live_bytes > context.peak_live_bytes)
        context.peak_live_bytes = context.live_bytes;
    return new_header + 1;
}


template <typename T>
class ContextAllocator {
public:
    using value_type = T;
    using is_always_equal = std::false_type;
    template <typename U> struct rebind { using other = ContextAllocator<U>; };
    Context* context = nullptr;

    ContextAllocator() noexcept = default;
    explicit ContextAllocator(Context& owner) noexcept : context(&owner) {}
    template <typename U>
    ContextAllocator(const ContextAllocator<U>& other) noexcept : context(other.context) {}

    T* allocate(std::size_t count) {
        if (!context || count > std::numeric_limits<std::size_t>::max() / sizeof(T))
            throw std::bad_alloc();
        void* memory = volia::runtime::allocate(*context, count * sizeof(T));
        if (!memory) throw std::bad_alloc();
        return static_cast<T*>(memory);
    }
    void deallocate(T* pointer, std::size_t) noexcept {
        if (context) volia::runtime::deallocate(*context, pointer);
    }
    template <typename U>
    bool operator==(const ContextAllocator<U>& other) const noexcept { return context == other.context; }
    template <typename U>
    bool operator!=(const ContextAllocator<U>& other) const noexcept { return !(*this == other); }
};

inline void copy_bytes(void* destination, const void* source, std::size_t size) noexcept {
    if (size && destination && source) std::memmove(destination, source, size);
}

inline void fill_bytes(void* destination, std::uint8_t value, std::size_t size) noexcept {
    if (size && destination) std::memset(destination, value, size);
}


// Segmented byte storage for binary formats larger than Volia's ordinary
// collection limit. Each segment is independently allocated and accounted
// against the owning runtime Context.
class ByteBuffer {
public:
    static constexpr std::size_t segment_size = 1024u * 1024u;
    static constexpr std::size_t maximum_size = 256u * 1024u * 1024u;

private:
    using Segment = std::vector<std::uint8_t, ContextAllocator<std::uint8_t>>;
    using SegmentAllocator = ContextAllocator<Segment>;
    using Segments = std::vector<Segment, SegmentAllocator>;

    Context* context_;
    Segments segments_;
    std::size_t size_ = 0;

public:
    explicit ByteBuffer(Context& context)
        : context_(&context), segments_(SegmentAllocator(context)) {}

    ByteBuffer(const ByteBuffer&) = delete;
    ByteBuffer& operator=(const ByteBuffer&) = delete;
    ByteBuffer(ByteBuffer&&) = default;
    ByteBuffer& operator=(ByteBuffer&&) = default;

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

    bool append(std::uint8_t byte) noexcept {
        return append(&byte, 1);
    }

    bool append(const std::uint8_t* source, std::size_t count) noexcept {
        if (count == 0) return true;
        if (!source)
            return context_->fail(Status::invalid_argument, "VOLIA_BYTE_BUFFER_SOURCE",
                                  "Не задано джерело байтів.");
        if (count > maximum_size - size_)
            return context_->fail(Status::collection_limit, "VOLIA_BYTE_BUFFER_LIMIT",
                                  "Перевищено максимальний розмір байтового буфера.");
        const std::size_t original_size = size_;
        const std::size_t original_segment_count = segments_.size();
        const std::size_t original_last_size = original_segment_count
            ? segments_.back().size() : 0;
        std::size_t consumed = 0;
        try {
            while (consumed < count) {
                if (segments_.empty() || segments_.back().size() == segment_size) {
                    segments_.emplace_back(ContextAllocator<std::uint8_t>(*context_));
                    segments_.back().reserve(segment_size);
                }
                Segment& segment = segments_.back();
                const std::size_t available = segment_size - segment.size();
                const std::size_t amount = (count - consumed < available)
                    ? count - consumed : available;
                segment.insert(segment.end(), source + consumed, source + consumed + amount);
                consumed += amount;
                size_ += amount;
            }
        } catch (const std::bad_alloc&) {
            // Append has all-or-nothing semantics, including failures after
            // one or more complete segments have already been populated.
            while (segments_.size() > original_segment_count)
                segments_.pop_back();
            if (original_segment_count && segments_.back().size() > original_last_size)
                segments_.back().resize(original_last_size);
            size_ = original_size;
            return context_->fail(Status::out_of_memory, "VOLIA_BYTE_BUFFER_MEMORY",
                                  "Не вдалося виділити пам'ять для байтового буфера.");
        }
        return true;
    }

    bool read(std::size_t index, std::uint8_t& output) const noexcept {
        if (index >= size_)
            return context_->fail(Status::invalid_argument, "VOLIA_BYTE_BUFFER_INDEX",
                                  "Індекс байтового буфера поза межами.");
        output = segments_[index / segment_size][index % segment_size];
        return true;
    }

    bool write(std::size_t index, std::uint8_t value) noexcept {
        if (index >= size_)
            return context_->fail(Status::invalid_argument, "VOLIA_BYTE_BUFFER_INDEX",
                                  "Індекс байтового буфера поза межами.");
        segments_[index / segment_size][index % segment_size] = value;
        return true;
    }

    bool copy_to(std::uint8_t* destination, std::size_t capacity) const noexcept {
        if (capacity < size_ || (size_ && !destination))
            return context_->fail(Status::invalid_argument, "VOLIA_BYTE_BUFFER_DESTINATION",
                                  "Буфер призначення замалий або не заданий.");
        std::size_t offset = 0;
        for (const auto& segment : segments_) {
            if (!segment.empty()) {
                std::memcpy(destination + offset, segment.data(), segment.size());
                offset += segment.size();
            }
        }
        return true;
    }

    bool copy_range_to(std::uint8_t* destination, std::size_t offset,
                       std::size_t count) const noexcept {
        if (offset > size_ || count > size_ - offset || (count && !destination))
            return context_->fail(Status::invalid_argument, "VOLIA_BYTE_BUFFER_RANGE",
                                  "Діапазон байтового буфера поза межами.");
        std::size_t remaining = count;
        std::size_t source_offset = offset;
        std::size_t destination_offset = 0;
        while (remaining) {
            const std::size_t segment_index = source_offset / segment_size;
            const std::size_t segment_offset = source_offset % segment_size;
            const Segment& segment = segments_[segment_index];
            const std::size_t available = segment.size() - segment_offset;
            const std::size_t amount = remaining < available ? remaining : available;
            std::memcpy(destination + destination_offset,
                        segment.data() + segment_offset, amount);
            source_offset += amount;
            destination_offset += amount;
            remaining -= amount;
        }
        return true;
    }
};

} // namespace volia::runtime
