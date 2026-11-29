cmake_minimum_required(VERSION 3.16)
project(stonescript LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(stone_core
  src/lexer.cpp
)
target_include_directories(stone_core PUBLIC include)
target_compile_options(stone_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(stonec src/main.cpp)
target_link_libraries(stonec PRIVATE stone_core)

enable_testing()
add_executable(test_lexer tests/test_lexer.cpp)
target_link_libraries(test_lexer PRIVATE stone_core)
add_test(NAME lexer COMMAND test_lexer)
