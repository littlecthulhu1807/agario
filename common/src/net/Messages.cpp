#include "../../include/common/net/Messages.hpp"

#include "common/net/ProtocolError.hpp"

namespace agario::net::msg {

namespace {

// Lists are written as: u16 count, then the items.
template <class T>
void writeList(ByteWriter& w, const std::vector<T>& items) {
    if (items.size() > 0xFFFF) throw ProtocolError("list too long");
    w.u16(static_cast<std::uint16_t>(items.size()));
    for (const T& item : items) item.write(w);
}

template <class T>
std::vector<T> readList(ByteReader& r) {
    const std::uint16_t count = r.u16();
    r.requireItems(count, T::kWireSize);
    std::vector<T> items;
    items.reserve(count);
    for (std::uint16_t i = 0; i < count; ++i) items.push_back(T::read(r));
    return items;
}

}  // namespace

// ---- shared ---------------------------------------------------------------

void Food::write(ByteWriter& w) const { w.u32(id); w.f32(x); w.f32(y); }
Food Food::read(ByteReader& r) {
    Food f;
    f.id = r.u32(); f.x = r.f32(); f.y = r.f32();
    return f;
}

void CellState::write(ByteWriter& w) const {
    w.u32(playerId); w.f32(x); w.f32(y); w.f32(mass);
}
CellState CellState::read(ByteReader& r) {
    CellState c;
    c.playerId = r.u32(); c.x = r.f32(); c.y = r.f32(); c.mass = r.f32();
    return c;
}

// ---- TCP ------------------------------------------------------------------

void Hello::write(ByteWriter& w) const { w.u16(protocolVersion); w.string(nickname); }
Hello Hello::read(ByteReader& r) {
    Hello h;
    h.protocolVersion = r.u16();
    h.nickname = r.string();
    return h;
}

void Welcome::write(ByteWriter& w) const {
    w.u32(playerId); w.u32(token); w.u16(udpPort);
    w.u8(tickRate); w.u8(snapshotRate);
    w.f32(worldWidth); w.f32(worldHeight);
}
Welcome Welcome::read(ByteReader& r) {
    Welcome m;
    m.playerId = r.u32(); m.token = r.u32(); m.udpPort = r.u16();
    m.tickRate = r.u8(); m.snapshotRate = r.u8();
    m.worldWidth = r.f32(); m.worldHeight = r.f32();
    return m;
}

void Reject::write(ByteWriter& w) const { w.u8(static_cast<std::uint8_t>(reason)); }
Reject Reject::read(ByteReader& r) {
    Reject m;
    m.reason = static_cast<RejectReason>(r.u8());
    return m;
}

void FoodInit::write(ByteWriter& w) const { writeList(w, food); }
FoodInit FoodInit::read(ByteReader& r) {
    FoodInit m;
    m.food = readList<Food>(r);
    return m;
}

void FoodUpdate::write(ByteWriter& w) const {
    if (eaten.size() > 0xFFFF) throw ProtocolError("list too long");
    w.u16(static_cast<std::uint16_t>(eaten.size()));
    for (std::uint32_t id : eaten) w.u32(id);
    writeList(w, spawned);
}
FoodUpdate FoodUpdate::read(ByteReader& r) {
    FoodUpdate m;
    const std::uint16_t count = r.u16();
    r.requireItems(count, 4);
    m.eaten.reserve(count);
    for (std::uint16_t i = 0; i < count; ++i) m.eaten.push_back(r.u32());
    m.spawned = readList<Food>(r);
    return m;
}

void PlayerJoined::write(ByteWriter& w) const { w.u32(playerId); w.string(nickname); }
PlayerJoined PlayerJoined::read(ByteReader& r) {
    PlayerJoined m;
    m.playerId = r.u32();
    m.nickname = r.string();
    return m;
}

void PlayerLeft::write(ByteWriter& w) const { w.u32(playerId); }
PlayerLeft PlayerLeft::read(ByteReader& r) {
    PlayerLeft m;
    m.playerId = r.u32();
    return m;
}

void Died::write(ByteWriter& w) const { w.u32(killerId); w.f32(finalMass); }
Died Died::read(ByteReader& r) {
    Died m;
    m.killerId = r.u32();
    m.finalMass = r.f32();
    return m;
}

// ---- UDP ------------------------------------------------------------------

void Input::write(ByteWriter& w) const { w.u32(seq); w.f32(dirX); w.f32(dirY); }
Input Input::read(ByteReader& r) {
    Input m;
    m.seq = r.u32(); m.dirX = r.f32(); m.dirY = r.f32();
    return m;
}

void Snapshot::write(ByteWriter& w) const {
    w.u32(tick); w.u32(lastInputSeq);
    writeList(w, cells);
}
Snapshot Snapshot::read(ByteReader& r) {
    Snapshot m;
    m.tick = r.u32();
    m.lastInputSeq = r.u32();
    m.cells = readList<CellState>(r);
    return m;
}

}