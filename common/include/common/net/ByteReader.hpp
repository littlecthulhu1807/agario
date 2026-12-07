#ifndef AGARIO_BYTEREADER_HPP
#define AGARIO_BYTEREADER_HPP


#include <cstdint>
#include <span>
#include <string>

namespace agario::net {

    // Bounds-checked little-endian reader. Every read throws ProtocolError
    // if the buffer is too short. The buffer must outlive the reader.
    class ByteReader {
    public:
        explicit ByteReader(std::span<const std::uint8_t> data) : data_(data) {}

        std::uint8_t  u8();
        std::uint16_t u16();
        std::uint32_t u32();
        float         f32();
        std::string   string();

        std::size_t remaining() const { return data_.size() - pos_; }
        bool atEnd() const { return remaining() == 0; }

        // Call before reading a list: verifies count * itemSize bytes are really
        // there, so a lying count can't make us allocate or loop wildly.
        void requireItems(std::size_t count, std::size_t itemSize) const;

    private:
        void need(std::size_t n) const;

        std::span<const std::uint8_t> data_;
        std::size_t pos_ = 0;
    };

}


#endif //AGARIO_BYTEREADER_HPP
