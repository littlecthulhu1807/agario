#include "../../include/common/net/Framing.hpp"

#include "common/net/ProtocolError.hpp"

namespace agario::net {

    std::vector<std::uint8_t> frameTcp(TcpType type, const ByteWriter& payload) {
        const std::size_t length = 1 + payload.size();      // type byte + payload
        if (length > kMaxTCPFrameSize) throw ProtocolError("TCP frame too large");

        ByteWriter w;
        w.u16(static_cast<std::uint16_t>(length));
        w.u8(static_cast<std::uint8_t>(type));
        std::vector<std::uint8_t> out = w.bytes();
        out.insert(out.end(), payload.bytes().begin(), payload.bytes().end());
        return out;
    }

    std::vector<std::uint8_t> frameUdp(UdpType type, std::uint32_t sessionId,
                                       std::uint32_t token, const ByteWriter& payload) {
        if (kUdpHeaderSize + payload.size() > kMaxUDPPacketSize)
            throw ProtocolError("UDP packet too large");

        ByteWriter w;
        w.u8(static_cast<std::uint8_t>(type));
        w.u32(sessionId);
        w.u32(token);
        std::vector<std::uint8_t> out = w.bytes();
        out.insert(out.end(), payload.bytes().begin(), payload.bytes().end());
        return out;
    }

    std::uint16_t decodeTcpLength(const std::uint8_t* prefix) {
        return static_cast<std::uint16_t>(prefix[0] | (prefix[1] << 8));
    }

    UdpHeader readUdpHeader(ByteReader& r) {
        UdpHeader h;
        h.type = static_cast<UdpType>(r.u8());
        h.sessionId = r.u32();
        h.token = r.u32();
        return h;
    }

}
