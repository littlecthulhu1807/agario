#ifndef AGARIO_MESSAGES_HPP
#define AGARIO_MESSAGES_HPP


#include <cstdint>
#include <string>
#include <vector>

#include "common/net/ByteReader.hpp"
#include "common/net/ByteWriter.hpp"
#include "common/net/Protocol.hpp"

namespace agario::net::msg {

// ---- shared sub-structures ------------------------------------------------

struct Food {
    static constexpr std::size_t kWireSize = 12;
    std::uint32_t id = 0;
    float x = 0, y = 0;
    void write(ByteWriter& w) const;
    static Food read(ByteReader& r);
};

struct CellState {
    static constexpr std::size_t kWireSize = 16;
    std::uint32_t playerId = 0;
    float x = 0, y = 0;
    float mass = 0;
    void write(ByteWriter& w) const;
    static CellState read(ByteReader& r);
};

// ---- TCP messages ---------------------------------------------------------

struct Hello {                      // C -> S
    static constexpr TcpType kType = TcpType::Hello;
    std::uint16_t protocolVersion = kProtocolVersion;
    std::string nickname;
    void write(ByteWriter& w) const;
    static Hello read(ByteReader& r);
};

struct Welcome {                    // S -> C
    static constexpr TcpType kType = TcpType::Welcome;
    std::uint32_t playerId = 0;     // doubles as the UDP session id
    std::uint32_t token = 0;        // secret for UDP packets
    std::uint16_t udpPort = 0;
    std::uint8_t tickRate = 0;
    std::uint8_t snapshotRate = 0;
    float worldWidth = 0, worldHeight = 0;
    void write(ByteWriter& w) const;
    static Welcome read(ByteReader& r);
};

struct Reject {                     // S -> C
    static constexpr TcpType kType = TcpType::Reject;
    RejectReason reason = RejectReason::ServerFull;
    void write(ByteWriter& w) const;
    static Reject read(ByteReader& r);
};

struct FoodInit {                   // S -> C, once after Welcome
    static constexpr TcpType kType = TcpType::FoodInit;
    std::vector<Food> food;
    void write(ByteWriter& w) const;
    static FoodInit read(ByteReader& r);
};

struct FoodUpdate {                 // S -> C, whenever food changed
    static constexpr TcpType kType = TcpType::FoodUpdate;
    std::vector<std::uint32_t> eaten;
    std::vector<Food> spawned;
    void write(ByteWriter& w) const;
    static FoodUpdate read(ByteReader& r);
};

struct PlayerJoined {               // S -> C
    static constexpr TcpType kType = TcpType::PlayerJoined;
    std::uint32_t playerId = 0;
    std::string nickname;
    void write(ByteWriter& w) const;
    static PlayerJoined read(ByteReader& r);
};

struct PlayerLeft {                 // S -> C
    static constexpr TcpType kType = TcpType::PlayerLeft;
    std::uint32_t playerId = 0;
    void write(ByteWriter& w) const;
    static PlayerLeft read(ByteReader& r);
};

struct Died {                       // S -> C
    static constexpr TcpType kType = TcpType::Died;
    std::uint32_t killerId = 0;
    float finalMass = 0;
    void write(ByteWriter& w) const;
    static Died read(ByteReader& r);
};

struct Respawn {                    // C -> S (no payload)
    static constexpr TcpType kType = TcpType::Respawn;
    void write(ByteWriter&) const {}
    static Respawn read(ByteReader&) { return {}; }
};

// ---- UDP messages ---------------------------------------------------------

struct Bind {                       // C -> S (identity is in the UDP header)
    static constexpr UdpType kType = UdpType::Bind;
    void write(ByteWriter&) const {}
    static Bind read(ByteReader&) { return {}; }
};

struct BindAck {                    // S -> C
    static constexpr UdpType kType = UdpType::BindAck;
    void write(ByteWriter&) const {}
    static BindAck read(ByteReader&) { return {}; }
};

struct Input {                      // C -> S
    static constexpr UdpType kType = UdpType::Input;
    std::uint32_t seq = 0;          // increases with every input sent
    float dirX = 0, dirY = 0;       // direction from the cell towards the mouse
    void write(ByteWriter& w) const;
    static Input read(ByteReader& r);
};

struct Snapshot {                   // S -> C
    static constexpr UdpType kType = UdpType::Snapshot;
    std::uint32_t tick = 0;
    std::uint32_t lastInputSeq = 0; // newest input the server has applied
    std::vector<CellState> cells;
    void write(ByteWriter& w) const;
    static Snapshot read(ByteReader& r);
};

}


#endif //AGARIO_MESSAGES_HPP
