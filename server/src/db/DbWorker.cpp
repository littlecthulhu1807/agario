#include "DbWorker.h"

#include <iostream>

namespace agario::server {

namespace {
constexpr std::size_t kMaxQueuedJobs = 1000;
constexpr auto kReconnectInterval = std::chrono::seconds(2);
constexpr auto kPingAfterIdle = std::chrono::seconds(30);
}

DbWorker::DbWorker(boost::asio::io_context& io, DbConfig config)
    : io_(io), db_(std::move(config)) {
    Database::libraryInit();                // once, before any DB thread exists
    thread_ = std::thread([this] { run(); });
}

DbWorker::~DbWorker() {
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
    Database::libraryEnd();
}

bool DbWorker::enqueue(Job job) {
    {
        std::lock_guard lock(mutex_);
        if (stop_ || queue_.size() >= kMaxQueuedJobs) return false;
        queue_.push_back(std::move(job));
    }
    wake_.notify_one();
    return true;
}

void DbWorker::run() {
    Database::threadInit();
    ensureConnected();                      // try right away, so the first job is fast

    for (;;) {
        Job job;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return stop_ || !queue_.empty(); });
            if (stop_) break;               // pending jobs are dropped on shutdown
            job = std::move(queue_.front());
            queue_.pop_front();
        }

        ensureConnected();
        try {
            job(db_);
        } catch (const std::exception& e) {
            // Printing from this thread is rare and only on bugs; acceptable.
            std::cerr << "[db] job threw: " << e.what() << "\n";
        }
        lastUsed_ = Clock::now();
    }

    db_.disconnect();
    connected_ = false;
    Database::threadEnd();
}

// Makes sure db_ has a working connection if at all possible, without ever
// hammering a dead server: a new attempt is made at most every 2 seconds.
void DbWorker::ensureConnected() {
    const auto now = Clock::now();

    if (db_.connected()) {
        // Idle connections can be dropped by the server; check before reuse.
        if (now - lastUsed_ < kPingAfterIdle || db_.ping()) {
            connected_ = true;
            return;
        }
        db_.disconnect();
    }

    if (lastAttempt_ != Clock::time_point{} && now - lastAttempt_ < kReconnectInterval) {
        connected_ = false;
        return;
    }
    lastAttempt_ = now;
    connected_ = db_.connect();
}

}