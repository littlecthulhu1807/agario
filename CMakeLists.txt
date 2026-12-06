cmake_minimum_required(VERSION 3.28)
project(agario LANGUAGES CXX)

# ---- Language settings ----
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)               # -std=c++20, not gnu++20 (more portable)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)       # lets VS Code IntelliSense see real flags

# ---- Static linking policy ----
set(BUILD_SHARED_LIBS OFF)                  # every library we fetch builds as .a/.lib
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # /MT on MSVC

# ---- Output: binaries land directly in <build dir> ----
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)   # multi-config generators (VS, Xcode)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} ${CMAKE_BINARY_DIR})
endforeach()

# ---- Default build type for single-config generators ----
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---- OS suffix ----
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

# ---- Shared per-target configuration ----
function(agario_configure_target target base_name)
    set_target_properties(${target} PROPERTIES
            OUTPUT_NAME ${base_name}_${AGARIO_OS_SUFFIX})   # .exe is added automatically on Windows

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        # Bundle the C++ runtime into the binary
        target_link_options(${target} PRIVATE -static-libstdc++ -static-libgcc)
    endif()
endfunction()

add_subdirectory(server)
add_subdirectory(client)