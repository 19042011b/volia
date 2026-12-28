#include "../src/volia_u32.hpp"
#include "../src/volia_runtime_core.hpp"

#include <cstdint>
#include <vector>

#include <cassert>
#include <limits>

int main() {
    using volia::runtime::U32;

    const auto zero = U32::from_number(0.0);
    const auto max = U32::from_number(4294967295.0);
    assert(zero && zero->value == 0u);
    assert(max && max->value == 0xffffffffu);
    assert(!U32::from_number(-1.0));
    assert(!U32::from_number(4294967296.0));
    assert(!U32::from_number(1.5));
    assert(!U32::from_number(std::numeric_limits<double>::infinity()));
    assert(!U32::from_number(std::numeric_limits<double>::quiet_NaN()));

    const U32 all{0xffffffffu};
    assert(all.wrapping_add(U32{1u}).value == 0u);
    assert(U32{0u}.wrapping_sub(U32{1u}).value == 0xffffffffu);
    assert(all.wrapping_mul(U32{2u}).value == 0xfffffffeu);

    const U32 a{0x0f0f0f0fu};
    const U32 b{0x33333333u};
    assert(a.bit_and(b).value == 0x03030303u);
    assert(a.bit_or(b).value == 0x3f3f3f3fu);
    assert(a.bit_xor(b).value == 0x3c3c3c3cu);
    assert(U32{0u}.bit_not().value == 0xffffffffu);

    assert(U32{1u}.shift_left(31).value == 0x80000000u);
    assert(U32{0x80000000u}.shift_right(31).value == 1u);
    assert(U32{0xffffffffu}.shift_left(32).value == 0u);
    assert(U32{0xffffffffu}.shift_right(32).value == 0u);
    assert(U32{0x12345678u}.rotate_left(8).value == 0x34567812u);
    assert(U32{0x12345678u}.rotate_right(8).value == 0x78123456u);
    assert(U32{0x12345678u}.rotate_left(32).value == 0x12345678u);

    const auto bytes = U32{0x12345678u}.to_big_endian();
    assert(bytes[0] == 0x12u && bytes[1] == 0x34u &&
           bytes[2] == 0x56u && bytes[3] == 0x78u);
    assert(U32::from_big_endian(bytes).value == 0x12345678u);

    // Segmented byte buffers cross segment boundaries without using a
    // single allocation larger than the runtime's per-allocation limit.
    {
        volia::runtime::Context context;
        volia::runtime::ByteBuffer buffer(context);
        std::vector<std::uint8_t> input(volia::runtime::ByteBuffer::segment_size + 3u);
        for (std::size_t i = 0; i < input.size(); ++i)
            input[i] = static_cast<std::uint8_t>(i & 0xffu);
        assert(buffer.append(input.data(), input.size()));
        assert(buffer.size() == input.size());
        std::uint8_t value = 0;
        assert(buffer.read(volia::runtime::ByteBuffer::segment_size - 1u, value));
        assert(value == 0xffu);
        assert(buffer.read(volia::runtime::ByteBuffer::segment_size, value));
        assert(value == 0u);
        assert(buffer.write(volia::runtime::ByteBuffer::segment_size + 1u, 0xA5u));
        assert(buffer.read(volia::runtime::ByteBuffer::segment_size + 1u, value));
        assert(value == 0xA5u);
        std::vector<std::uint8_t> output(input.size());
        assert(buffer.copy_to(output.data(), output.size()));
        assert(output[volia::runtime::ByteBuffer::segment_size + 1u] == 0xA5u);
        assert(context.live_bytes >= input.size());
        std::vector<std::uint8_t> range(4u);
        assert(buffer.copy_range_to(range.data(), volia::runtime::ByteBuffer::segment_size - 2u, range.size()));
        assert(range[0] == 0xFEu && range[1] == 0xFFu &&
               range[2] == 0x00u && range[3] == 0xA5u);
        assert(!buffer.copy_range_to(range.data(), buffer.size() - 1u, range.size()));
    }

    // A failed multi-segment append must leave the buffer unchanged.
    {
        volia::runtime::Context context;
        context.limits.max_live_bytes =
            volia::runtime::ByteBuffer::segment_size + 2048u;
        volia::runtime::ByteBuffer buffer(context);
        std::vector<std::uint8_t> input(
            volia::runtime::ByteBuffer::segment_size + 1u, 0x5Au);
        assert(!buffer.append(input.data(), input.size()));
        assert(buffer.size() == 0u);
        assert(buffer.empty());
        std::uint8_t value = 0;
        assert(!buffer.read(0u, value));
    }

    return 0;
}
