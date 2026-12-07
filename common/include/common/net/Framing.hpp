#ifndef AGARIO_FRAMING_HPP
#define AGARIO_FRAMING_HPP


#include <cstdint>
#include <vector>

#include "common/net/ByteReader.hpp"
#include "common/net/ByteWriter.hpp"
#include "common/net/Protocol.hpp"

namespace agario::net {

    // TCP frame:  [u16 length][u8 type][payload]   (length = type byte + payload)
    // UDP packet: [u8 type][u32 sessionId][u32 token][payload]

    constexpr std::size_t kTcpLengthPrefixSize = 2;
    constexpr std::size_t kUdpHeaderSize = 9;

    struct UdpHeader {
        UdpType type{};
        std::uint32_t sessionId = 0;
        std::uint32_t token = 0;
    };

    std::vector<std::uint8_t> frameTcp(TcpType type, const ByteWriter& payload);
    std::vector<std::uint8_t> frameUdp(UdpType type, std::uint32_t sessionId,
                                       std::uint32_t token, const ByteWriter& payload);

    // Reads the 2-byte length prefix of an incoming TCP frame.
    std::uint16_t decodeTcpLength(const std::uint8_t* prefix);

    // Reads the 9-byte header of an incoming UDP packet.
    UdpHeader readUdpHeader(ByteReader& r);

    // Convenience: serialize a message straight into a ready-to-send buffer.
    template <class Msg>
    std::vector<std::uint8_t> encodeTcp(const Msg& msg) {
        ByteWriter w;
        msg.write(w);
        return frameTcp(Msg::kType, w);
    }

    template <class Msg>
    std::vector<std::uint8_t> encodeUdp(std::uint32_t sessionId, std::uint32_t token,
                                        const Msg& msg) {
        ByteWriter w;
        msg.write(w);
        return frameUdp(Msg::kType, sessionId, token, w);
    }

}


#endif //AGARIO_FRAMING_HPP
