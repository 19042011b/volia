#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace volia::runtime {

// Exact 32-bit unsigned arithmetic primitives for the Volia runtime.
// This helper is intentionally separate from the language Value variant:
// exposing it to Volia requires matching interpreter, semantic, and native
// code-generation integration.
struct U32 {
    std::uint32_t value = 0;

    constexpr U32() noexcept = default;
    explicit constexpr U32(std::uint32_t raw) noexcept : value(raw) {}

    static std::optional<U32> from_number(double number) noexcept {
        if (!std::isfinite(number) || number < 0.0 ||
            number > 4294967295.0 || std::floor(number) != number) {
            return std::nullopt;
        }
        return U32{static_cast<std::uint32_t>(number)};
    }

    constexpr U32 wrapping_add(U32 other) const noexcept {
        return U32{static_cast<std::uint32_t>(value + other.value)};
    }

    constexpr U32 wrapping_sub(U32 other) const noexcept {
        return U32{static_cast<std::uint32_t>(value - other.value)};
    }

    constexpr U32 wrapping_mul(U32 other) const noexcept {
        return U32{static_cast<std::uint32_t>(
            static_cast<std::uint64_t>(value) * other.value)};
    }

    constexpr U32 bit_and(U32 other) const noexcept {
        return U32{value & other.value};
    }

    constexpr U32 bit_or(U32 other) const noexcept {
        return U32{value | other.value};
    }

    constexpr U32 bit_xor(U32 other) const noexcept {
        return U32{value ^ other.value};
    }

    constexpr U32 bit_not() const noexcept {
        return U32{static_cast<std::uint32_t>(~value)};
    }

    constexpr U32 shift_left(std::uint32_t count) const noexcept {
        return count >= 32 ? U32{0} : U32{static_cast<std::uint32_t>(value << count)};
    }

    constexpr U32 shift_right(std::uint32_t count) const noexcept {
        return count >= 32 ? U32{0} : U32{value >> count};
    }

    constexpr U32 rotate_left(std::uint32_t count) const noexcept {
        const std::uint32_t n = count % 32;
        return n == 0 ? *this
                      : U32{static_cast<std::uint32_t>((value << n) | (value >> (32 - n)))};
    }

    constexpr U32 rotate_right(std::uint32_t count) const noexcept {
        const std::uint32_t n = count % 32;
        return n == 0 ? *this
                      : U32{static_cast<std::uint32_t>((value >> n) | (value << (32 - n)))};
    }

    constexpr std::array<std::uint8_t, 4> to_big_endian() const noexcept {
        return {{
            static_cast<std::uint8_t>(value >> 24),
            static_cast<std::uint8_t>(value >> 16),
            static_cast<std::uint8_t>(value >> 8),
            static_cast<std::uint8_t>(value)
        }};
    }

    static constexpr U32 from_big_endian(
        const std::array<std::uint8_t, 4>& bytes) noexcept {
        return U32{(static_cast<std::uint32_t>(bytes[0]) << 24) |
                   (static_cast<std::uint32_t>(bytes[1]) << 16) |
                   (static_cast<std::uint32_t>(bytes[2]) << 8) |
                   static_cast<std::uint32_t>(bytes[3])};
    }
};

} // namespace volia::runtime
