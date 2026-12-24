cmake_minimum_required(VERSION 3.16)
project(mindstone VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# MSVC: link the C++ runtime statically, so mindstone.exe (and every game
# made with mindstone build) is a single file with no DLLs to install.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
  # The sources are UTF-8 (box-drawing characters, Portuguese messages).
  set(MINDSTONE_WARNINGS /W4 /utf-8 /permissive- /D_CRT_SECURE_NO_WARNINGS)
else()
  set(MINDSTONE_WARNINGS -Wall -Wextra -Wpedantic)
endif()

# OFF builds only the portable core (the Android app uses this).
option(MINDSTONE_BUILD_CLI "Build the mindstone command-line tool and the tests" ON)

# The language and the frame-based runtime: no terminal, no readline.
add_library(stone_core STATIC
  src/ast_dump.cpp
  src/color.cpp
  src/diagnostic.cpp
  src/interpreter.cpp
  src/lexer.cpp
  src/natives.cpp
  src/parser.cpp
  src/runtime.cpp
  src/screen.cpp
  src/source.cpp
  src/storage.cpp
  src/value.cpp
)
target_include_directories(stone_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(stone_core PRIVATE ${MINDSTONE_WARNINGS})
set_target_properties(stone_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(NOT MINDSTONE_BUILD_CLI)
  return()
endif()

# Terminal I/O and the interactive console.
add_library(stone_cli STATIC
  src/bundle.cpp
  src/console.cpp
  src/terminal.cpp
  src/terminal_posix.cpp
  src/terminal_windows.cpp
  src/terminal_runner.cpp
)
target_link_libraries(stone_cli PUBLIC stone_core)
target_compile_options(stone_cli PRIVATE ${MINDSTONE_WARNINGS})

# The console uses GNU readline for history and line editing when available.
find_path(READLINE_INCLUDE_DIR readline/readline.h)
find_library(READLINE_LIBRARY readline)
if(READLINE_INCLUDE_DIR AND READLINE_LIBRARY)
  target_compile_definitions(stone_cli PRIVATE MINDSTONE_HAVE_READLINE)
  target_include_directories(stone_cli PRIVATE ${READLINE_INCLUDE_DIR})
  target_link_libraries(stone_cli PUBLIC ${READLINE_LIBRARY})
  message(STATUS "mindstone: console with readline")
else()
  message(STATUS "mindstone: readline not found, console uses basic line input")
endif()

add_executable(mindstone src/mindstone.cpp)
target_link_libraries(mindstone PRIVATE stone_cli)
target_compile_options(mindstone PRIVATE ${MINDSTONE_WARNINGS})
if(WIN32)
  if(MSVC)
    target_sources(mindstone PRIVATE windows/mindstone.manifest)
  else()
    enable_language(RC)
    target_sources(mindstone PRIVATE windows/mindstone.rc)
    # MinGW: no libstdc++/libgcc/winpthread DLLs next to the .exe.
    target_link_options(mindstone PRIVATE -static)
  endif()
endif()

# Release packages link the C++ runtime statically, so the binary runs on
# systems with an older or different libstdc++.
option(MINDSTONE_STATIC_RUNTIME "Link libstdc++ and libgcc statically (Linux)" OFF)
if(MINDSTONE_STATIC_RUNTIME AND NOT APPLE)
  target_link_options(mindstone PRIVATE -static-libstdc++ -static-libgcc)
endif()

include(GNUInstallDirs)
install(TARGETS mindstone RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY examples/ DESTINATION ${CMAKE_INSTALL_DATADIR}/mindstone/examples
        FILES_MATCHING PATTERN "*.ss")
install(FILES README.md docs/SPEC.md DESTINATION ${CMAKE_INSTALL_DOCDIR})

enable_testing()
foreach(t source lexer parser interpreter runtime)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE stone_core)
  target_compile_options(test_${t} PRIVATE ${MINDSTONE_WARNINGS})
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

# Every sample script must parse without errors.
file(GLOB SAMPLE_SCRIPTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/scripts/*.stone)
foreach(script ${SAMPLE_SCRIPTS})
  get_filename_component(name ${script} NAME_WE)
  add_test(NAME script_${name} COMMAND mindstone --check ${script})
endforeach()

# The examples must run without runtime errors.
foreach(example hello snake cripta)
  add_test(NAME example_${example}
           COMMAND mindstone --no-storage --seed 3 --frames 300 --press 20:down --press 60:left
                   ${CMAKE_SOURCE_DIR}/examples/${example}.ss)
endforeach()

# mindstone build: pack a game with imports, then run the executable from
# another folder, where only the packed copies of the scripts can be found.
add_test(NAME bundle_build
         COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/main.ss --name "Teste" -o ${CMAKE_BINARY_DIR}/bundle_game${CMAKE_EXECUTABLE_SUFFIX})
set_tests_properties(bundle_build PROPERTIES FIXTURES_SETUP bundle PASS_REGULAR_EXPRESSION "lib/Ajudante.ss")
add_test(NAME bundle_run COMMAND ${CMAKE_BINARY_DIR}/bundle_game${CMAKE_EXECUTABLE_SUFFIX} --no-storage --frames 3)
set_tests_properties(bundle_run PROPERTIES FIXTURES_REQUIRED bundle WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                     PASS_REGULAR_EXPRESSION "ok 42 ajudante 3")
add_test(NAME bundle_rejects_script_args COMMAND ${CMAKE_BINARY_DIR}/bundle_game${CMAKE_EXECUTABLE_SUFFIX} outro.ss)
set_tests_properties(bundle_rejects_script_args PROPERTIES FIXTURES_REQUIRED bundle WILL_FAIL TRUE)
