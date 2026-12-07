#include "Session.hpp"

#include <iostream>

#include "common/net/Framing.hpp"
#include "common/net/ProtocolError.hpp"

namespace asio = boost::asio;
using asio::ip::tcp;
using boost::system::error_code;

namespace {
constexpr std::size_t kMaxClientFrame = 256;      // clients only send tiny messages
constexpr std::size_t kMaxQueuedBytes = 1 << 20;  // 1 MiB backlog = client can't keep up
}

namespace agario::server {

Session::Session(tcp::socket socket, std::uint32_t id, SessionListener& listener)
    : socket_(std::move(socket)),
      listener_(listener),
      id_(id),
      connectedAt_(Clock::now()),
      lastUdpActivity_(connectedAt_) {
    error_code ec;
    socket_.set_option(tcp::no_delay(true), ec);   // don't let Nagle delay small messages
}

void Session::start() {
    readHeader();
}

void Session::markJoined(std::string nickname, std::uint32_t token) {
    joined_ = true;
    nickname_ = std::move(nickname);
    token_ = token;
    touchUdp();    // the UDP inactivity timeout starts counting from now
}

void Session::bindUdp(const asio::ip::udp::endpoint& endpoint) {
    udpEndpoint_ = endpoint;
    udpBound_ = true;
}

// ---- reading ---------------------------------------------------------------

void Session::readHeader() {
    auto self = shared_from_this();
    asio::async_read(socket_, asio::buffer(header_),
        [this, self](error_code ec, std::size_t) {
            if (ec) { fail(ec.message()); return; }

            const std::size_t length = net::decodeTcpLength(header_.data());
            if (length < 1 || length > kMaxClientFrame) {
                fail("bad frame length " + std::to_string(length));
                return;
            }
            readBody(length);
        });
}

void Session::readBody(std::size_t length) {
    body_.resize(length);
    auto self = shared_from_this();
    asio::async_read(socket_, asio::buffer(body_),
        [this, self](error_code ec, std::size_t) {
            if (ec) { fail(ec.message()); return; }

            try {
                net::ByteReader reader(body_);
                const auto type = static_cast<net::TcpType>(reader.u8());
                listener_.onTcpMessage(*this, type, reader);
            } catch (const net::ProtocolError& e) {
                fail(std::string("protocol error: ") + e.what());
                return;
            }

            if (closed_) { fail("closed by server"); return; }
            readHeader();                  // re-arm for the next frame
        });
}

// ---- writing ---------------------------------------------------------------

void Session::send(Buffer frame) {
    if (closed_ || !frame) return;

    queuedBytes_ += frame->size();
    if (queuedBytes_ > kMaxQueuedBytes) {
        std::cout << "[tcp] session " << id_ << " too slow, disconnecting\n";
        close();
        return;
    }
    queue_.push_back(std::move(frame));
    if (!writing_) writeNext();
}

void Session::sendThenClose(Buffer frame) {
    send(std::move(frame));
    closeWhenFlushed_ = true;
    if (!writing_) close();
}

void Session::writeNext() {
    writing_ = true;
    auto self = shared_from_this();
    // The buffer stays in the queue (alive) until its write has completed.
    asio::async_write(socket_, asio::buffer(*queue_.front()),
        [this, self](error_code ec, std::size_t) {
            if (ec) { fail(ec.message()); return; }

            queuedBytes_ -= queue_.front()->size();
            queue_.pop_front();
            if (!queue_.empty()) { writeNext(); return; }

            writing_ = false;
            if (closeWhenFlushed_) close();
        });
}

// ---- closing ---------------------------------------------------------------

void Session::close() {
    if (closed_) return;
    closed_ = true;
    error_code ec;
    socket_.shutdown(tcp::socket::shutdown_both, ec);
    socket_.close(ec);     // pending reads/writes complete with operation_aborted
}

void Session::fail(const std::string& reason) {
    close();
    if (notified_) return;
    notified_ = true;
    std::cout << "[tcp] session " << id_ << " closed: " << reason << "\n";
    listener_.onSessionClosed(*this);   // may drop the last map reference; we are
                                        // kept alive by the handler's `self`
}

} // namespace agario::server
