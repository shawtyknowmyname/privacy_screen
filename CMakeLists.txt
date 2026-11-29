cmake_minimum_required(VERSION 3.25)

project(privacy_screen
    VERSION 1.0.1
    LANGUAGES CXX
    DESCRIPTION "One-way screen privacy for Windows remote-desktop hosts"
)

if(NOT WIN32)
    message(FATAL_ERROR "privacy_screen is Windows-only")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc)
    add_compile_definitions(
        _CRT_SECURE_NO_WARNINGS
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        UNICODE
        _UNICODE
    )
endif()

add_subdirectory(src)

option(PRIVACY_SCREEN_BUILD_TESTS "Build unit tests" ON)
if(PRIVACY_SCREEN_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(tests)
endif()
