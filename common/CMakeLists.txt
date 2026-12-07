add_library(agario_common STATIC
        src/version.cpp
        src/net/ByteWriter.cpp
        src/net/ByteReader.cpp
        src/net/Messages.cpp
        src/net/Framing.cpp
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

# ---- Protocol self-test ----------------------------------------------------
# Not a deliverable, so it is kept out of <root>/build.
add_executable(agario_protocol_test tests/protocol_test.cpp)
target_link_libraries(agario_protocol_test PRIVATE agario_common)
agario_link_static(agario_protocol_test)
foreach(cfg "" _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
    set_target_properties(agario_protocol_test PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY${cfg} ${CMAKE_CURRENT_BINARY_DIR})
endforeach()