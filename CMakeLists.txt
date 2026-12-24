cmake_minimum_required(VERSION 3.20)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" SPSOCKET_VERSION)
string(STRIP "${SPSOCKET_VERSION}" SPSOCKET_VERSION)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS version.txt)
project(SPSocket VERSION "${SPSOCKET_VERSION}" LANGUAGES CXX)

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
target_include_directories(SPSocket PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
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
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/SPSocket")
    target_include_directories(SPSocket PUBLIC "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
    install(TARGETS SPSocket EXPORT SPSocketTargets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    install(DIRECTORY include/SPSocket DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT SPSocketTargets NAMESPACE SPSocket:: DESTINATION "${package_dir}")
    configure_package_config_file(cmake/SPSocketConfig.cmake.in SPSocketConfig.cmake
        INSTALL_DESTINATION "${package_dir}" NO_SET_AND_CHECK_MACRO)
    write_basic_package_version_file(SPSocketConfigVersion.cmake COMPATIBILITY ExactVersion)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/SPSocketConfig.cmake"
                  "${CMAKE_CURRENT_BINARY_DIR}/SPSocketConfigVersion.cmake"
        DESTINATION "${package_dir}")

    option(SPSOCKET_BUILD_TESTS "Build SPSocket tests" ON)
    if(SPSOCKET_BUILD_TESTS)
        enable_testing()
        find_package(GTest CONFIG QUIET)
        if(NOT TARGET GTest::gtest_main)
            include(FetchContent)
            set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
            set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
            if(MSVC)
                set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
            endif()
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
