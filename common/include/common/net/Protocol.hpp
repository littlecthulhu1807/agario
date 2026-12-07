#ifndef AGARIO_PROTOCOL_HPP
#define AGARIO_PROTOCOL_HPP

#include <cstddef>
#include <cstdint>

namespace agario::net {

    //TCP and UDP are separate port spaces, so one number can serve both
    constexpr std::int16_t kDefaultPort = 7777;
    constexpr std::uint16_t kProtocolVersion = 1;

    constexpr std::uint8_t kTickRate = 30; // simulation Hz
    constexpr std::uint8_t kSnapshotRate = 15; // snapshot Hz (every 2nd tick)

    constexpr std::size_t kMaxPlayers = 50;
    constexpr std::size_t kMaxNicknameBytes = 16;

    constexpr std::size_t kMaxTCPFrameSize = 65535; // type byte + payload (u16 length prefix)
    constexpr std::size_t kMaxUDPPacketSize = 1200; // whole datagram, safely under the MTU

    enum class TcpType : std::uint8_t {
        Hello        = 1,   // C -> S
        Welcome      = 2,   // S -> C
        Reject       = 3,   // S -> C
        FoodInit     = 4,   // S -> C
        FoodUpdate   = 5,   // S -> C
        PlayerJoined = 6,   // S -> C
        PlayerLeft   = 7,   // S -> C
        Died         = 8,   // S -> C
        Respawn      = 9,   // C -> S
    };

    enum class UdpType : std::uint8_t {
        Bind     = 1,       // C -> S
        BindAck  = 2,       // S -> C
        Input    = 3,       // C -> S
        Snapshot = 4,       // S -> C
    };

    enum class RejectReason : std::uint8_t {
        ServerFull  = 1,
        BadVersion  = 2,
        BadNickname = 3,
    };

}


#endif //AGARIO_PROTOCOL_HPP
