cmake_minimum_required(VERSION 3.20)
project(carteret CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SANITIZE "Build with ASan and UBSan" OFF)
add_compile_options(-Wall -Wextra -g)
if(SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()

enable_testing()
add_executable(simple_book_test simple_book/main.cpp)
add_test(NAME simple_book COMMAND simple_book_test)

add_executable(wire_test itch/wire_test.cpp)
add_test(NAME wire COMMAND wire_test)

add_executable(messages_test itch/messages_test.cpp)
add_test(NAME messages COMMAND messages_test)

add_executable(message_count_test itch/message_count_test.cpp)
add_test(NAME message_count COMMAND message_count_test)

add_executable(count_messages tools/count_messages.cpp)
target_include_directories(count_messages PRIVATE .)
