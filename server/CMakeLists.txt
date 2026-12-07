# Game simulation as a library, so the executable and the tests share it.
add_library(agario_server_core STATIC
        src/game/GameConfig.cpp
        src/game/World.cpp
        src/UdpChannel.cpp
        src/UdpChannel.h
        src/GameServer.cpp
        src/GameServer.h
)
target_include_directories(agario_server_core PUBLIC src)
target_link_libraries(agario_server_core PUBLIC agario_common)

add_executable(agario_server
        src/main.cpp
        src/Server.cpp
        src/GameServer.cpp
        src/Session.cpp
        src/UdpChannel.cpp
)
target_link_libraries(agario_server PRIVATE agario_server_core)

set_target_properties(agario_server PROPERTIES
        OUTPUT_NAME "agario_server-${AGARIO_OS_SUFFIX}")

agario_link_static(agario_server)

agario_add_test(agario_game_test tests/game_test.cpp agario_server_core)