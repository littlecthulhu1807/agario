#ifndef AGARIO_DATABASE_H
#define AGARIO_DATABASE_H

#include <cstdint>
#include <string>

struct st_mysql;   // the connector's MYSQL type; keeps <mysql.h> out of our headers

namespace agario::server {

    struct DbConfig {
        std::string host = "127.0.0.1";
        std::uint16_t port = 3306;
        std::string user = "agario";
        std::string password;
        std::string name = "agario";

        static DbConfig fromEnvironment();
    };

    // One MySQL connection. NOT thread-safe: use it only from the DB worker thread.
    class Database {
    public:
        explicit Database(DbConfig config);
        ~Database();
        Database(const Database&) = delete;
        Database& operator=(const Database&) = delete;

        bool connect();                         // false -> see lastError()
        void disconnect();
        bool connected() const { return conn_ != nullptr; }
        bool ping();                            // true if the connection still works
        std::string serverVersion() const;
        const std::string& lastError() const { return lastError_; }

        // Connector bookkeeping. Call libraryInit() once before any thread uses a
        // Database; threadInit()/threadEnd() at the start/end of every thread that does.
        static void libraryInit();
        static void libraryEnd();
        static void threadInit();
        static void threadEnd();

    private:
        DbConfig config_;
        st_mysql* conn_ = nullptr;
        std::string lastError_;
    };

}


#endif //AGARIO_DATABASE_H
