#ifndef AGARIO_BYTEWRITER_HPP
#define AGARIO_BYTEWRITER_HPP

#include <cstdint>
#include <string_view>
#include <vector>

namespace agario::net {

    // Appends values to a byte buffer in little-endian order.
    class ByteWriter {
    public:
        void u8(std::uint8_t v);
        void u16(std::uint16_t v);
        void u32(std::uint32_t v);
        void f32(float v);
        void string(std::string_view s);    // u8 length + bytes, max 255

        const std::vector<std::uint8_t>& bytes() const { return buf_; }
        std::size_t size() const { return buf_.size(); }

    private:
        std::vector<std::uint8_t> buf_;
    };

}


#endif //AGARIO_BYTEWRITER_HPP
