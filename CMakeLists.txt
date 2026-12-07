cmake_minimum_required(VERSION 3.24)
project(agario LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# OS Suffix------------------------------------------
if(WIN32)
    set(AGARIO_OS_SUFFIX "windows")
elseif(APPLE)
    set(AGARIO_OS_SUFFIX "macos")
elseif(UNIX)
    set(AGARIO_OS_SUFFIX "linux")
else()
    message(FATAL_ERROR "Unsupported platform")
endif()
message(STATUS "Target OS suffix: ${AGARIO_OS_SUFFIX}")

# Output into <root>/build ---------------------------------------------
# The per-config variants stop multi-config generators (e.g. Visual Studio)
# from adding Debug/Release subfolders.
set(AGARIO_OUTPUT_DIR ${CMAKE_SOURCE_DIR}/build)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${AGARIO_OUTPUT_DIR})
foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} ${AGARIO_OUTPUT_DIR})
endforeach()

# Static linking helper -------------------------------------------------
# Windows/MinGW: fully static, no DLLs to ship.
# Linux/macOS: system libs (libc, X11, OpenGL, Cocoa) can't be linked
# statically, so we only statically link the compiler runtime.
function(agario_link_static target)
    if(WIN32)
        target_link_options(${target} PRIVATE -static -static-libgcc -static-libstdc++)
    elseif(NOT APPLE)
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
    endif()
endfunction()

# ---- Test helper -----------------------------------------------------------
# Tests are not deliverables, so they stay in the build tree, not <root>/build.
function(agario_add_test target source)
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE ${ARGN})
    agario_link_static(${target})
    foreach(cfg "" _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
        set_target_properties(${target} PROPERTIES
                RUNTIME_OUTPUT_DIRECTORY${cfg} ${CMAKE_CURRENT_BINARY_DIR})
    endforeach()
endfunction()

# ---- Dependencies ----------------------------------------------------------
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)           # show download progress in CLion
set(BUILD_SHARED_LIBS OFF)            # everything static

# Boost (Asio only). Bump the version here when you want a newer Boost.
set(BOOST_VERSION_TAG 1.90.0)
set(BOOST_INCLUDE_LIBRARIES asio)
set(BOOST_SKIP_INSTALL_RULES ON)
FetchContent_Declare(Boost
        URL https://github.com/boostorg/boost/releases/download/boost-${BOOST_VERSION_TAG}/boost-${BOOST_VERSION_TAG}-cmake.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP ON
        EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(Boost)

# Sub-projects ----------------------------------------------------------
add_subdirectory(common)
add_subdirectory(server)
add_subdirectory(client)