add_executable(agario_server
        src/main.cpp
        src/Server.cpp
        src/Session.cpp
)
target_link_libraries(agario_server PRIVATE agario_common)

set_target_properties(agario_server PROPERTIES
        OUTPUT_NAME "agario_server-${AGARIO_OS_SUFFIX}")

agario_link_static(agario_server)