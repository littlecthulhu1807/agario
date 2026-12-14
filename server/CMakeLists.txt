# ---- MariaDB Connector/C: built as a shared library with our own GCC ---------
# Works with MySQL 8.0 (same wire protocol). Shared on purpose: see docs/database.md.
# TLS backend: the connector's default (SChannel on Windows). We don't enable
# TLS on our connection yet; the DB user uses mysql_native_password, which is
# built into the core library and needs no plugin.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)       # CMake 4 rejects very old cmake_minimum_required
set(WITH_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(WITH_CURL OFF CACHE BOOL "" FORCE)
set(WITH_EXTERNAL_ZLIB OFF CACHE BOOL "" FORCE)

# Optional client plugins. As a subproject the connector has no install layout,
# so plugins built as separate modules fail their install rules. Therefore:
#   OFF    = not built at all (the auth and remote-io plugins accept this)
#   STATIC = compiled into libmariadb itself, no separate file (needed for
#            pvio_shmem, which rejects OFF)
foreach(plugin
        DIALOG CLIENT_ED25519 PARSEC CACHING_SHA2_PASSWORD SHA256_PASSWORD
        AUTH_GSSAPI_CLIENT MYSQL_CLEAR_PASSWORD REMOTEIO)
    set(CLIENT_PLUGIN_${plugin} OFF CACHE STRING "" FORCE)
endforeach()
set(CLIENT_PLUGIN_PVIO_SHMEM STATIC CACHE STRING "" FORCE)

# Safety net: a destination for any plugin that still builds as a module.
set(INSTALL_PLUGINDIR "plugins" CACHE STRING "" FORCE)

if(MINGW)
    # Keep libgcc out of the DLL's imports, as with our executables.
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -static-libgcc")
endif()

FetchContent_Declare(mariadb_connector
        GIT_REPOSITORY https://github.com/mariadb-corporation/mariadb-connector-c.git
        GIT_TAG        v3.4.11
        GIT_SHALLOW    ON
        EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(mariadb_connector)

# ---- Game simulation (no networking, no database) ---------------------------
add_library(agario_server_core STATIC
        src/game/GameConfig.cpp
        src/game/World.cpp
)
target_include_directories(agario_server_core PUBLIC src)
target_link_libraries(agario_server_core PUBLIC agario_common)

# ---- Database access ---------------------------------------------------------
add_library(agario_server_db STATIC
        src/db/Database.cpp
        src/db/DbWorker.cpp
)
target_include_directories(agario_server_db
        PUBLIC  src
        PRIVATE ${mariadb_connector_SOURCE_DIR}/include
        ${mariadb_connector_BINARY_DIR}/include)
target_link_libraries(agario_server_db PUBLIC agario_common PRIVATE libmariadb)

# ---- Server executable --------------------------------------------------------
add_executable(agario_server
        src/main.cpp
        src/Server.cpp
        src/GameServer.cpp
        src/Session.cpp
        src/UdpChannel.cpp
)
target_link_libraries(agario_server PRIVATE agario_server_core agario_server_db)

set_target_properties(agario_server PROPERTIES
        OUTPUT_NAME "agario_server-${AGARIO_OS_SUFFIX}")

agario_link_static(agario_server)

# The one non-static dependency: put the connector library next to the executable.
add_custom_command(TARGET agario_server POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:libmariadb> $<TARGET_FILE_DIR:agario_server>
        COMMENT "Copying the MariaDB connector next to the server executable")

# Linux/macOS: let the executable find the library in its own folder.
# (Untested; we verify the cross-platform build in step 11.)
if(APPLE)
    set_target_properties(agario_server PROPERTIES BUILD_RPATH "@loader_path")
elseif(UNIX)
    set_target_properties(agario_server PROPERTIES BUILD_RPATH "$ORIGIN")
endif()

# ---- Tests (kept out of <root>/build) -----------------------------------------
agario_add_test(agario_game_test tests/game_test.cpp agario_server_core)