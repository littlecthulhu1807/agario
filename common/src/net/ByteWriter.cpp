#include "../../include/common/net/ByteWriter.hpp"

#include <bit>

#include "common/net/ProtocolError.hpp"

namespace agario::net {

    void ByteWriter::u8(std::uint8_t v) { buf_.push_back(v); }

    void ByteWriter::u16(std::uint16_t v) {
        u8(static_cast<std::uint8_t>(v & 0xFF));
        u8(static_cast<std::uint8_t>(v >> 8));
    }

    void ByteWriter::u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            u8(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
    }

    void ByteWriter::f32(float v) {
        static_assert(sizeof(float) == 4);
        u32(std::bit_cast<std::uint32_t>(v));   // IEEE-754 bits, written as a u32
    }

    void ByteWriter::string(std::string_view s) {
        if (s.size() > 255) throw ProtocolError("string too long");
        u8(static_cast<std::uint8_t>(s.size()));
        buf_.insert(buf_.end(), s.begin(), s.end());
    }

}