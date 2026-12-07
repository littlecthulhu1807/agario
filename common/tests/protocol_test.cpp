#include <cstdio>
#include <span>

#include "common/net/Framing.hpp"
#include "common/net/Messages.hpp"
#include "common/net/ProtocolError.hpp"

using namespace agario::net;

static int failures = 0;
#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);          \
            ++failures;                                                  \
        }                                                                \
    } while (0)

template <class F>
static bool throwsProtocolError(F&& f) {
    try { f(); } catch (const ProtocolError&) { return true; }
    return false;
}

int main() {
    // 1. Byte order is little-endian, regardless of the host.
    {
        ByteWriter w;
        w.u32(0x01020304);
        CHECK((w.bytes() == std::vector<std::uint8_t>{4, 3, 2, 1}));
    }

    // 2. TCP round trip: Hello.
    {
        msg::Hello in;
        in.nickname = "Alice";
        const auto frame = encodeTcp(in);

        CHECK(decodeTcpLength(frame.data()) == frame.size() - kTcpLengthPrefixSize);
        ByteReader r(std::span<const std::uint8_t>(frame).subspan(kTcpLengthPrefixSize));
        CHECK(static_cast<TcpType>(r.u8()) == TcpType::Hello);
        const auto out = msg::Hello::read(r);
        CHECK(out.nickname == "Alice");
        CHECK(out.protocolVersion == kProtocolVersion);
        CHECK(r.atEnd());
    }

    // 3. UDP round trip: a full 50-cell snapshot fits in one datagram.
    {
        msg::Snapshot in;
        in.tick = 1234;
        in.lastInputSeq = 99;
        for (std::uint32_t i = 0; i < kMaxPlayers; ++i)
            in.cells.push_back({i, i * 1.5f, i * 2.5f, 100.f + i});

        const auto packet = encodeUdp(7, 0xDEADBEEF, in);
        CHECK(packet.size() == kUdpHeaderSize + 10 + 16 * kMaxPlayers);
        CHECK(packet.size() <= kMaxUDPPacketSize);

        ByteReader r(packet);
        const UdpHeader h = readUdpHeader(r);
        CHECK(h.type == UdpType::Snapshot);
        CHECK(h.sessionId == 7);
        CHECK(h.token == 0xDEADBEEF);

        const auto out = msg::Snapshot::read(r);
        CHECK(out.tick == 1234);
        CHECK(out.cells.size() == kMaxPlayers);
        CHECK(out.cells[49].mass == 149.f);
        CHECK(r.atEnd());

        // 4. Truncated packet is rejected, not read out of bounds.
        ByteReader cut(std::span<const std::uint8_t>(packet).first(packet.size() - 1));
        readUdpHeader(cut);
        CHECK(throwsProtocolError([&] { msg::Snapshot::read(cut); }));
    }

    // 5. A hostile list count ("65535 items", no data) is rejected.
    {
        const std::vector<std::uint8_t> evil{0xFF, 0xFF};
        ByteReader r(evil);
        CHECK(throwsProtocolError([&] { msg::FoodInit::read(r); }));
    }

    // 6. Oversized nickname cannot be serialized.
    {
        ByteWriter w;
        CHECK(throwsProtocolError([&] { w.string(std::string(256, 'x')); }));
    }

    // 7. Floats survive bit-exactly.
    {
        msg::Input in{5, 0.123456789f, -987.654f};
        ByteWriter w;
        in.write(w);
        ByteReader r(w.bytes());
        const auto out = msg::Input::read(r);
        CHECK(out.seq == 5 && out.dirX == in.dirX && out.dirY == in.dirY);
    }

    std::printf(failures == 0 ? "all protocol tests passed\n"
                              : "%d protocol test(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}