cmake_minimum_required(VERSION 3.20)
project(SPSocketPackageConsumer LANGUAGES CXX)

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../../version.txt" expected_version LIMIT_COUNT 1)
find_package(SPSocket "${expected_version}" EXACT CONFIG REQUIRED
    PATHS "${CMAKE_PREFIX_PATH}" NO_DEFAULT_PATH)

add_executable(package_consumer main.cpp)
target_link_libraries(package_consumer PRIVATE SPSocket::SPSocket)
enable_testing()
add_test(NAME SPSocketPackageConsumer COMMAND package_consumer)
