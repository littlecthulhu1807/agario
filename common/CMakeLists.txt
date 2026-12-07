add_library(agario_common STATIC
        src/version.cpp
        src/net/ByteWriter.cpp
        src/net/ByteReader.cpp
        src/net/Messages.cpp
        src/net/Framing.cpp
        include/common/Rules.hpp
)
target_include_directories(agario_common PUBLIC include)

# Asio is exposed PUBLICly so server and client both inherit it.
target_link_libraries(agario_common PUBLIC Boost::asio)

target_compile_definitions(agario_common PUBLIC
        BOOST_ASIO_NO_DEPRECATED)

if(WIN32)
    # Asio on Windows needs Winsock, and a minimum Windows version (10).
    target_compile_definitions(agario_common PUBLIC _WIN32_WINNT=0x0A00)
    target_link_libraries(agario_common PUBLIC ws2_32 mswsock)
endif()

agario_add_test(agario_protocol_test tests/protocol_test.cpp agario_common)