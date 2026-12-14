#include "Database.h"

#include <cstdlib>
#include <mysql.h>

namespace agario::server {

namespace {
std::string env(const char* name, std::string fallback) {
    const char* value = std::getenv(name);
    return (value && *value) ? std::string(value) : std::move(fallback);
}
}  // namespace

DbConfig DbConfig::fromEnvironment() {
    DbConfig c;
    c.host = env("AGARIO_DB_HOST", c.host);
    c.user = env("AGARIO_DB_USER", c.user);
    c.password = env("AGARIO_DB_PASSWORD", "");
    c.name = env("AGARIO_DB_NAME", c.name);
    try {
        c.port = static_cast<std::uint16_t>(std::stoi(env("AGARIO_DB_PORT", "3306")));
    } catch (const std::exception&) {
        c.port = 3306;
    }
    return c;
}

Database::Database(DbConfig config) : config_(std::move(config)) {}

Database::~Database() { disconnect(); }

bool Database::connect() {
    disconnect();

    MYSQL* conn = mysql_init(nullptr);
    if (!conn) { lastError_ = "out of memory"; return false; }

    // Short timeouts: a dead database must not hang the worker for minutes.
    const unsigned int timeoutSeconds = 5;
    mysql_options(conn, MYSQL_OPT_CONNECT_TIMEOUT, &timeoutSeconds);
    mysql_options(conn, MYSQL_OPT_READ_TIMEOUT, &timeoutSeconds);
    mysql_options(conn, MYSQL_OPT_WRITE_TIMEOUT, &timeoutSeconds);
    mysql_options(conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");

    if (!mysql_real_connect(conn, config_.host.c_str(), config_.user.c_str(),
                            config_.password.c_str(), config_.name.c_str(),
                            config_.port, nullptr, 0)) {
        lastError_ = std::string(mysql_error(conn)) + " (error " +
                     std::to_string(mysql_errno(conn)) + ")";
        mysql_close(conn);
        return false;
    }

    conn_ = conn;
    lastError_.clear();
    return true;
}

void Database::disconnect() {
    if (conn_) mysql_close(conn_);
    conn_ = nullptr;
}

bool Database::ping() {
    if (!conn_) return false;
    if (mysql_ping(conn_) == 0) return true;
    lastError_ = mysql_error(conn_);
    return false;
}

std::string Database::serverVersion() const {
    return conn_ ? std::string(mysql_get_server_info(conn_)) : std::string();
}

void Database::libraryInit() { mysql_library_init(0, nullptr, nullptr); }
void Database::libraryEnd()  { mysql_library_end(); }
void Database::threadInit()  { mysql_thread_init(); }
void Database::threadEnd()   { mysql_thread_end(); }

}