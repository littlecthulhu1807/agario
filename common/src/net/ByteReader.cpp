#include "../../include/common/net/ByteReader.hpp"

#include <bit>

#include "common/net/ProtocolError.hpp"

namespace agario::net {

    void ByteReader::need(std::size_t n) const {
        if (n > remaining()) throw ProtocolError("truncated packet");
    }

    void ByteReader::requireItems(std::size_t count, std::size_t itemSize) const {
        need(count * itemSize);     // count is at most 65535, so no overflow
    }

    std::uint8_t ByteReader::u8() {
        need(1);
        return data_[pos_++];
    }

    std::uint16_t ByteReader::u16() {
        need(2);
        const auto v = static_cast<std::uint16_t>(data_[pos_] | (data_[pos_ + 1] << 8));
        pos_ += 2;
        return v;
    }

    std::uint32_t ByteReader::u32() {
        need(4);
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
            v |= static_cast<std::uint32_t>(data_[pos_ + i]) << (8 * i);
        pos_ += 4;
        return v;
    }

    float ByteReader::f32() { return std::bit_cast<float>(u32()); }

    std::string ByteReader::string() {
        const std::size_t len = u8();
        need(len);
        std::string s(reinterpret_cast<const char*>(data_.data() + pos_), len);
        pos_ += len;
        return s;
    }

}