cmake_minimum_required(VERSION 3.16)
project(stonescript LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(stone_core
  src/ast_dump.cpp
  src/diagnostic.cpp
  src/lexer.cpp
  src/parser.cpp
  src/source.cpp
)
target_include_directories(stone_core PUBLIC include)
target_compile_options(stone_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(stonec src/main.cpp)
target_link_libraries(stonec PRIVATE stone_core)

enable_testing()
foreach(t source lexer parser)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE stone_core)
  target_compile_options(test_${t} PRIVATE -Wall -Wextra)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

# Every sample script must parse without errors.
file(GLOB SAMPLE_SCRIPTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/scripts/*.stone)
foreach(script ${SAMPLE_SCRIPTS})
  get_filename_component(name ${script} NAME_WE)
  add_test(NAME script_${name} COMMAND stonec --check ${script})
endforeach()
