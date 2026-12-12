cmake_minimum_required(VERSION 3.25)

project(privacy_screen
    VERSION 1.1.0
    LANGUAGES CXX
    DESCRIPTION "One-way screen privacy for Windows remote-desktop hosts"
)

if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "privacy_screen builds only on Windows with MSVC")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static CRT: the exe is copied around as a single file and must not depend
# on the Visual C++ Redistributable being installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Release builds get a PDB too: it ships with each release so that a minidump from the field
# resolves to functions and source lines.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)

# A newer compiler may add warnings; `cmake --compile-no-warning-as-error` builds anyway.
set(CMAKE_COMPILE_WARNING_AS_ERROR ON)

find_package(wil CONFIG REQUIRED)

include(cmake/compiler_options.cmake)
include(cmake/product_info.cmake)

add_subdirectory(src)

option(PRIVACY_SCREEN_BUILD_TESTS "Build unit tests" ON)
if(PRIVACY_SCREEN_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(tests)
endif()
