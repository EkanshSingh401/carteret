cmake_minimum_required(VERSION 3.24)
project(carteret CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)    # clang-tidy reads this

option(SANITIZE "Build with ASan and UBSan" OFF)
add_compile_options(-g)
if(SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()

# GoogleTest 1.18.0. The hash makes the download fail if the file ever changes.
include(FetchContent)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/releases/download/v1.18.0/googletest-1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5)
FetchContent_MakeAvailable(googletest)

# Set after GoogleTest so that only our own code gets these warnings.
add_compile_options(-Wall -Wextra)

enable_testing()
include(GoogleTest)

# Builds one test file and registers each TEST in it with ctest.
function(add_unit_test name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE GTest::gtest_main)
  gtest_discover_tests(${name})
endfunction()

add_unit_test(order_book_test simple_book/order_book_test.cpp)
add_unit_test(wire_test itch/wire_test.cpp)
add_unit_test(messages_test itch/messages_test.cpp)
add_unit_test(message_count_test itch/message_count_test.cpp)

add_executable(count_messages tools/count_messages.cpp)
target_include_directories(count_messages PRIVATE .)
