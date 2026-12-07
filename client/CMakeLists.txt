# ---- SFML 3.1.0 (static) ---------------------------------------------------
set(SFML_BUILD_AUDIO   OFF CACHE BOOL "" FORCE)   # not needed
set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)   # we use Asio instead
set(SFML_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_DOC      OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_TEST_SUITE OFF CACHE BOOL "" FORCE)
set(SFML_USE_STATIC_STD_LIBS ON CACHE BOOL "" FORCE)

FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG        3.1.0
        GIT_SHALLOW    ON
        EXCLUDE_FROM_ALL
        SYSTEM
)
FetchContent_MakeAvailable(SFML)

# ---- Client executable -----------------------------------------------------
add_executable(agario_client
        src/main.cpp
        src/Game.cpp
        src/ClientWorld.cpp
        src/NetworkClient.cpp
        src/Camera.cpp
        src/Renderer.cpp
)
target_link_libraries(agario_client PRIVATE agario_common SFML::Graphics)

set_target_properties(agario_client PROPERTIES
        OUTPUT_NAME "agario_client-${AGARIO_OS_SUFFIX}")

agario_link_static(agario_client)