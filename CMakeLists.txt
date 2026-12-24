cmake_minimum_required(VERSION 3.20)

project(SPSocket VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(SPSocket STATIC
    src/header.cpp
    src/md5.cpp
    src/codec.cpp
    src/buffers.cpp
    src/connection_context.cpp
    src/socket_error.cpp
    src/server_connection.cpp
    src/client_connection.cpp
    src/tcp_server.cpp
    src/udp_socket.cpp
)
add_library(SPSocket::SPSocket ALIAS SPSocket)
target_include_directories(SPSocket PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(SPSocket PUBLIC cxx_std_20)

if(WIN32)
    target_sources(SPSocket PRIVATE src/win32_socket.cpp)
    target_link_libraries(SPSocket PRIVATE ws2_32)
else()
    target_sources(SPSocket PRIVATE src/posix_socket.cpp)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(SPSocket PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
    target_compile_options(SPSocket PRIVATE /W4 /permissive-)
endif()

option(SPSOCKET_BUILD_BENCHMARKS "Build SPSocket microbenchmarks" OFF)
if(SPSOCKET_BUILD_BENCHMARKS)
    add_executable(SPSocket_benchmarks benchmarks/socket_bench.cpp)
    target_link_libraries(SPSocket_benchmarks PRIVATE SPSocket)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    option(SPSOCKET_BUILD_TESTS "Build SPSocket tests" ON)
    if(SPSOCKET_BUILD_TESTS)
        enable_testing()
        find_package(GTest CONFIG QUIET)
        if(NOT GTest_FOUND AND NOT TARGET GTest::gtest_main)
            include(FetchContent)
            set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
            set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
            FetchContent_Declare(googletest
                GIT_REPOSITORY https://github.com/google/googletest.git
                GIT_TAG v1.14.0
                GIT_SHALLOW TRUE)
            FetchContent_MakeAvailable(googletest)
        endif()
        add_executable(SPSocket_tests tests/codec_tests.cpp tests/transport_tests.cpp)
        target_link_libraries(SPSocket_tests PRIVATE SPSocket GTest::gtest_main)
        include(GoogleTest)
        gtest_discover_tests(SPSocket_tests)
    endif()
endif()
