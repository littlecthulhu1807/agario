#ifndef AGARIO_DBWORKER_H
#define AGARIO_DBWORKER_H


#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

#include <boost/asio.hpp>

#include "Database.h"

namespace agario::server {

// Runs database work on its own thread so the game loop never blocks on MySQL.
class DbWorker {
public:
    using Job = std::function<void(Database&)>;

    DbWorker(boost::asio::io_context& io, DbConfig config);
    ~DbWorker();                            // drops queued jobs, then joins the thread
    DbWorker(const DbWorker&) = delete;
    DbWorker& operator=(const DbWorker&) = delete;

    // Runs `work` on the DB thread. Its result is then handed to `done`, which
    // runs on the io_context thread (the game thread). Returns false if the
    // queue is full or the worker is shutting down; nothing runs in that case.
    //
    // `work` must check db.connected() itself and report failure in its Result.
    // If `work` throws, `done` is never called.
    template <class Result>
    bool submit(std::function<Result(Database&)> work, std::function<void(Result)> done) {
        return enqueue([this, work = std::move(work), done = std::move(done)](Database& db) {
            Result result = work(db);
            boost::asio::post(io_, [done, result = std::move(result)]() mutable {
                done(std::move(result));
            });
        });
    }

    bool connected() const { return connected_.load(); }

private:
    using Clock = std::chrono::steady_clock;

    bool enqueue(Job job);
    void run();
    void ensureConnected();

    boost::asio::io_context& io_;
    Database db_;                           // touched only by thread_ after startup

    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Job> queue_;
    bool stop_ = false;

    std::atomic<bool> connected_{false};
    Clock::time_point lastAttempt_{};       // DB thread only
    Clock::time_point lastUsed_{};          // DB thread only

    std::thread thread_;                    // declared last: starts after the rest exists
};

}


#endif //AGARIO_DBWORKER_H
