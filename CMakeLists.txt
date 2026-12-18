cmake_minimum_required(VERSION 3.24)
project(orderbook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(orderbook_options INTERFACE)
target_compile_options(
    orderbook_options
    INTERFACE -fsanitize=address,undefined -Wall -Wextra -Wpedantic -Wshadow
)
target_link_options(
    orderbook_options
    INTERFACE -fsanitize=address,undefined
)

# The engine is header-only (include/orderbook/*.hpp); the ITCH parser
# lives in src/. PUBLIC: users of orderbook also get the include path.
add_library(
    orderbook
    src/itch.cpp
)
target_include_directories(
    orderbook
    PUBLIC include
)
# Warnings and sanitizers for the library's own .cpp files too.
target_link_libraries(
    orderbook
    PRIVATE orderbook_options
)

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
)

FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(
    orderbook_tests
    tests/order_test.cpp
    tests/order_book_test.cpp
    tests/reduce_test.cpp
    tests/replace_test.cpp
    tests/itch_test.cpp
    tests/parse_message_test.cpp
)

target_link_libraries(
    orderbook_tests
    PRIVATE GTest::gtest_main
    orderbook_options
    orderbook
)

include(GoogleTest)
gtest_discover_tests(orderbook_tests)
