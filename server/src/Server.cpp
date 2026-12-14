#include "Server.hpp"

#include <iostream>

namespace asio = boost::asio;
using asio::ip::tcp;
using boost::system::error_code;

namespace agario::server {

namespace {
constexpr auto kDbCheckInterval = std::chrono::seconds(15);

struct DbStatus {
    bool ok = false;
    std::string version;
    std::string error;
};
}  // namespace

Server::Server(asio::io_context& io, std::uint16_t port)
    : acceptor_(io, tcp::endpoint(tcp::v4(), port)),
      udp_(io, port),
      db_(io, DbConfig::fromEnvironment()),
      dbTimer_(io),
      game_(io, udp_) {
    if (DbConfig::fromEnvironment().password.empty())
        std::cout << "[db] hint: AGARIO_DB_PASSWORD is not set\n";

    game_.start();
    accept();
    checkDatabase();
}

void Server::accept() {
    acceptor_.async_accept([this](error_code ec, tcp::socket socket) {
        if (ec == asio::error::operation_aborted) return;
        if (!ec) game_.onConnection(std::move(socket));
        accept();
    });
}

// Round trip through the worker thread. Logs only when the state changes, so a
// healthy database is silent and an outage is reported once, not every 15 s.
void Server::checkDatabase() {
    using Clock = std::chrono::steady_clock;

    db_.submit<DbStatus>(
        [](Database& db) {                  // runs on the DB thread
            if (!db.connected()) return DbStatus{false, "", db.lastError()};
            return DbStatus{true, db.serverVersion(), ""};
        },
        [this, sent = Clock::now()](DbStatus status) {   // runs on the game thread
            if (dbOk_ && *dbOk_ == status.ok) return;
            dbOk_ = status.ok;

            if (status.ok) {
                const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                    Clock::now() - sent).count();
                std::cout << "[db] connected: MySQL " << status.version
                          << " (worker round trip " << ms << " ms)\n";
            } else {
                std::cout << "[db] unavailable: " << status.error << "\n"
                          << "[db] the game keeps running; accounts and score saving "
                             "are disabled until the database is reachable\n";
            }
        });

    dbTimer_.expires_after(kDbCheckInterval);
    dbTimer_.async_wait([this](error_code ec) {
        if (!ec) checkDatabase();
    });
}

}

