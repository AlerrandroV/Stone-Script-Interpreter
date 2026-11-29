cmake_minimum_required(VERSION 3.16)
project(mindstone VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(stone_core
  src/ast_dump.cpp
  src/color.cpp
  src/console.cpp
  src/diagnostic.cpp
  src/interpreter.cpp
  src/lexer.cpp
  src/natives.cpp
  src/parser.cpp
  src/runtime.cpp
  src/screen.cpp
  src/source.cpp
  src/storage.cpp
  src/terminal.cpp
  src/value.cpp
)
target_include_directories(stone_core PUBLIC include)
target_compile_options(stone_core PRIVATE -Wall -Wextra -Wpedantic)

# The console uses GNU readline for history and line editing when available.
find_path(READLINE_INCLUDE_DIR readline/readline.h)
find_library(READLINE_LIBRARY readline)
if(READLINE_INCLUDE_DIR AND READLINE_LIBRARY)
  target_compile_definitions(stone_core PRIVATE MINDSTONE_HAVE_READLINE)
  target_include_directories(stone_core PRIVATE ${READLINE_INCLUDE_DIR})
  target_link_libraries(stone_core PUBLIC ${READLINE_LIBRARY})
  message(STATUS "mindstone: console with readline")
else()
  message(STATUS "mindstone: readline not found, console uses basic line input")
endif()

add_executable(mindstone src/mindstone.cpp)
target_link_libraries(mindstone PRIVATE stone_core)

include(GNUInstallDirs)
install(TARGETS mindstone RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY examples/ DESTINATION ${CMAKE_INSTALL_DATADIR}/mindstone/examples
        FILES_MATCHING PATTERN "*.ss")
install(FILES README.md docs/SPEC.md DESTINATION ${CMAKE_INSTALL_DOCDIR})

enable_testing()
foreach(t source lexer parser interpreter runtime)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE stone_core)
  target_compile_options(test_${t} PRIVATE -Wall -Wextra)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

# Every sample script must parse without errors.
file(GLOB SAMPLE_SCRIPTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/scripts/*.stone)
foreach(script ${SAMPLE_SCRIPTS})
  get_filename_component(name ${script} NAME_WE)
  add_test(NAME script_${name} COMMAND mindstone --check ${script})
endforeach()

# The examples must run without runtime errors.
foreach(example hello snake)
  add_test(NAME example_${example}
           COMMAND mindstone --no-storage --seed 3 --frames 300 --press 20:down --press 60:left
                   ${CMAKE_SOURCE_DIR}/examples/${example}.ss)
endforeach()
