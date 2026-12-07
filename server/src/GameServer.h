#ifndef AGARIO_GAMESERVER_H
#define AGARIO_GAMESERVER_H


#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <span>

#include <boost/asio.hpp>

#include "Buffer.hpp"
#include "Session.hpp"
#include "UdpChannel.h"
#include "common/net/Protocol.hpp"
#include "game/World.h"

namespace agario::server {

    // Owns the World and all client sessions, runs the fixed-rate tick, and
    // translates between network messages and game actions.
    class GameServer : public SessionListener {
    public:
        GameServer(boost::asio::io_context& io, UdpChannel& udp, GameConfig config = {});

        void start();                                         // tick loop + UDP handler
        void onConnection(boost::asio::ip::tcp::socket socket);

        // SessionListener
        void onTcpMessage(Session& session, net::TcpType type,
                          net::ByteReader& payload) override;
        void onSessionClosed(Session& session) override;

    private:
        using Clock = std::chrono::steady_clock;

        // network input
        void onUdpPacket(const boost::asio::ip::udp::endpoint& from,
                         std::span<const std::uint8_t> data);
        void handleHello(Session& session, const std::string& nickname,
                         std::uint16_t protocolVersion);
        void reject(Session& session, net::RejectReason reason);

        // tick
        void scheduleTick();
        void onTick();
        void broadcastEvents(const TickEvents& events);
        void sendSnapshots();
        void housekeeping();

        // helpers
        void broadcastTcp(const Buffer& frame, std::uint32_t exceptId = 0);
        Session* findSession(std::uint32_t id);
        std::size_t joinedCount() const;

        UdpChannel& udp_;
        World world_;
        boost::asio::steady_timer timer_;
        Clock::time_point nextTick_;

        std::map<std::uint32_t, std::shared_ptr<Session>> sessions_;   // key = session id
        std::uint32_t nextSessionId_ = 1;                              // 0 means "none"
        std::random_device tokenSource_;                               // OS entropy
    };

}


#endif //AGARIO_GAMESERVER_H
