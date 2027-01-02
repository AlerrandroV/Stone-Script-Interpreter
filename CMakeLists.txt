cmake_minimum_required(VERSION 3.16)
project(mindstone VERSION 0.4.0 LANGUAGES CXX)

# A new number here, on main, publishes a Release (.github/workflows/release.yml).
# The Android app reads it from this file; these two carry their own copy.
file(STRINGS include/stone/console.hpp version_line REGEX "kVersion = \"${PROJECT_VERSION}\"")
file(STRINGS windows/mindstone.manifest manifest_line REGEX "name=\"mindstone\" version=\"${PROJECT_VERSION}.0\"")
if(NOT version_line OR NOT manifest_line)
  message(FATAL_ERROR "The version ${PROJECT_VERSION} is not in include/stone/console.hpp or in windows/mindstone.manifest")
endif()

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

# With Emscripten (emcmake cmake), the web runtime instead: see web/.
if(EMSCRIPTEN)
  add_compile_options(-fwasm-exceptions)
  add_link_options(-fwasm-exceptions)
  set(MINDSTONE_BUILD_CLI OFF)
endif()

# Lua 5.4 (third_party/lua), compiled as C++: Lua errors become C++
# exceptions instead of longjmp, so they unwind the interpreter's code safely.
file(GLOB LUA_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/src/*.c)
set_source_files_properties(${LUA_SOURCES} PROPERTIES LANGUAGE CXX)
add_library(stone_lua STATIC ${LUA_SOURCES})
target_include_directories(stone_lua PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/src)
set_target_properties(stone_lua PROPERTIES POSITION_INDEPENDENT_CODE ON LINKER_LANGUAGE CXX)
if(UNIX)
  target_compile_definitions(stone_lua PRIVATE LUA_USE_POSIX)  # mkstemp instead of tmpnam
endif()
if(MSVC)
  target_compile_options(stone_lua PRIVATE /TP /wd4244 /wd4267 /wd4996)
else()
  target_compile_options(stone_lua PRIVATE -x c++ -w)
endif()

# The language and the frame-based runtime: no terminal, no readline.
add_library(stone_core STATIC
  src/advanced_math.cpp
  src/ast_dump.cpp
  src/audio.cpp
  src/audio_library.cpp
  src/bundle_format.cpp
  src/color.cpp
  src/compiler.cpp
  src/crypto.cpp
  src/diagnostic.cpp
  src/file_library.cpp
  src/image.cpp
  src/http.cpp
  src/http_library.cpp
  src/interpreter.cpp
  src/json_library.cpp
  src/lexer.cpp
  src/lua_bridge.cpp
  src/natives.cpp
  src/packages.cpp
  src/parser.cpp
  src/repl.cpp
  src/runtime.cpp
  src/screen.cpp
  src/source.cpp
  src/storage.cpp
  src/synth.cpp
  src/ui.cpp
  src/value.cpp
  src/vm.cpp
  src/zip.cpp
)
target_include_directories(stone_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(stone_core PRIVATE stone_lua)
target_compile_options(stone_core PRIVATE ${MINDSTONE_WARNINGS})
# math.Noise gives the same bits everywhere: no fused multiply-add (ARM, POWER,
# RISC-V, s390x), and SSE2 instead of the x87's longer numbers on 32-bit x86.
if(NOT MSVC)
  set(MINDSTONE_EXACT_MATH -ffp-contract=off -Os)  # small: every game carries it
  # Not check_cxx_source_compiles: including its module here changes how the
  # checks of libgit2 (cmake/libgit2.cmake) compile, and they fail.
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/x86_32.cpp "#ifndef __i386__\n#error no\n#endif\nint main() { return 0; }\n")
  try_compile(MINDSTONE_X86_32 ${CMAKE_CURRENT_BINARY_DIR}/x86_32 ${CMAKE_CURRENT_BINARY_DIR}/x86_32.cpp)
  if(MINDSTONE_X86_32)
    list(APPEND MINDSTONE_EXACT_MATH -msse2 -mfpmath=sse)
  endif()
  set_source_files_properties(src/advanced_math.cpp src/audio.cpp src/audio_library.cpp src/synth.cpp PROPERTIES COMPILE_OPTIONS "${MINDSTONE_EXACT_MATH}")
  # The loop that runs the scripts: fast before small, and the same results everywhere.
  set_source_files_properties(src/vm.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-O2")
endif()
# Four copies go in each APK: what does not run every frame is made small.
if(ANDROID)
  set_source_files_properties(src/apk.cpp src/audio_library.cpp src/bundle.cpp src/compiler.cpp src/file_library.cpp src/http.cpp src/http_library.cpp src/image.cpp src/image_convert.cpp src/json_library.cpp src/packages.cpp PROPERTIES COMPILE_OPTIONS -Oz)
endif()
set_target_properties(stone_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
  target_link_libraries(stone_core PRIVATE bcrypt)  # BCryptGenRandom, for signing keys
endif()

# mindstone-web.html: the interpreter as WebAssembly inside one HTML page,
# the runtime `mindstone build` puts web games in.
if(EMSCRIPTEN)
  add_executable(mindstone_web src/web_runner.cpp)
  target_link_libraries(mindstone_web PRIVATE stone_core)
  target_compile_options(mindstone_web PRIVATE ${MINDSTONE_WARNINGS})
  target_link_options(mindstone_web PRIVATE
    -sMODULARIZE=1 -sEXPORT_NAME=createMindstone -sSINGLE_FILE=1 -sSINGLE_FILE_BINARY_ENCODE=0 -sENVIRONMENT=web
    -sALLOW_MEMORY_GROWTH=1 -sFILESYSTEM=1 -lidbfs.js
    "-sEXPORTED_FUNCTIONS=_malloc,_free"
    "-sEXPORTED_RUNTIME_METHODS=FS,IDBFS,UTF8ToString,stringToNewUTF8,HEAPU8")
  add_custom_command(TARGET mindstone_web POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DJS=$<TARGET_FILE:mindstone_web> -DSHELL=${CMAKE_SOURCE_DIR}/web/shell.html
            -DOUT=${CMAKE_BINARY_DIR}/mindstone-web.html -P ${CMAKE_SOURCE_DIR}/web/assemble.cmake
    COMMENT "mindstone-web.html")
  set_property(TARGET mindstone_web APPEND PROPERTY LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html)
  return()
endif()

# `mindstone build`: the terminal tool and the Android IDE make games with it.
add_library(stone_build STATIC
  src/apk.cpp
  src/bundle.cpp
  src/image_convert.cpp
)
target_link_libraries(stone_build PUBLIC stone_core)
target_compile_options(stone_build PRIVATE ${MINDSTONE_WARNINGS})

# The history of a project, for the Android IDE. The terminal tool does not
# use it (a PC has git), so it is off, and nothing is downloaded.
option(MINDSTONE_BUILD_GIT "Build the project history on libgit2 (downloads it)" OFF)
if(MINDSTONE_BUILD_GIT)
  enable_language(C)
  include(cmake/libgit2.cmake)
  add_library(stone_git STATIC src/git.cpp src/git_remote.cpp)
  target_include_directories(stone_git PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
                                       PRIVATE ${libgit2_SOURCE_DIR}/include)
  target_link_libraries(stone_git PRIVATE libgit2package)
  target_compile_options(stone_git PRIVATE ${MINDSTONE_WARNINGS})
  set_target_properties(stone_git PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

if(NOT MINDSTONE_BUILD_CLI)
  return()
endif()

# Terminal I/O and the interactive console.
add_library(stone_cli STATIC
  src/console.cpp
  src/fetch.cpp
  src/http_curl.cpp
  src/terminal.cpp
  src/terminal_posix.cpp
  src/terminal_windows.cpp
  src/terminal_runner.cpp
  src/window_runner.cpp
  src/audio_sdl.cpp
)
find_package(Threads REQUIRED)
target_link_libraries(stone_cli PUBLIC stone_build stone_core Threads::Threads)
target_compile_options(stone_cli PRIVATE ${MINDSTONE_WARNINGS})

# The window runtime: SDL3, built from source and linked statically, so the
# binary stays a single file. SDL opens X11/Wayland, the GPU and gamepads
# only when a window is asked for, so terminal use needs none of them.
# SDL3 on Android needs the Java part of an app, which Termux does not have.
set(MINDSTONE_WINDOW_DEFAULT ON)
if(ANDROID)
  set(MINDSTONE_WINDOW_DEFAULT OFF)
endif()
option(MINDSTONE_WINDOW "Build the window runtime (downloads and builds SDL3)" ${MINDSTONE_WINDOW_DEFAULT})
if(MINDSTONE_WINDOW)
  include(FetchContent)
  if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
  endif()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  set(SDL_AUDIO ON CACHE BOOL "" FORCE)
  set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
  # Offline builds: -DFETCHCONTENT_SOURCE_DIR_SDL3=/path/to/SDL
  FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.4.20.tar.gz
    URL_HASH SHA256=5cb56d4223a41283f3c2baf6f1263fba171692409ae405a50417a7c8e7e28deb)
  FetchContent_MakeAvailable(SDL3)
  target_link_libraries(stone_cli PRIVATE SDL3::SDL3-static)
  target_compile_definitions(stone_cli PUBLIC MINDSTONE_HAVE_WINDOW)
  message(STATUS "mindstone: window runtime with SDL3")
endif()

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
install(DIRECTORY docs/manual DESTINATION ${CMAKE_INSTALL_DOCDIR})

enable_testing()
foreach(t source lexer parser interpreter runtime ui file)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE stone_core)
  target_compile_options(test_${t} PRIVATE ${MINDSTONE_WARNINGS})
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

# Signing and APK building for Android games (needs stone_cli).
add_executable(test_apk tests/test_apk.cpp)
target_link_libraries(test_apk PRIVATE stone_cli)
target_compile_options(test_apk PRIVATE ${MINDSTONE_WARNINGS})
target_compile_definitions(test_apk PRIVATE 
  MINDSTONE_TEST_RUNTIME_APK="${CMAKE_SOURCE_DIR}/tests/android/runtime.apk"
  MINDSTONE_TEST_RUNTIME_59_APK="${CMAKE_SOURCE_DIR}/tests/android/runtime-59.apk"
  MINDSTONE_TEST_OLD_RUNTIME_APK="${CMAKE_SOURCE_DIR}/tests/android/runtime-0.2.apk"
  MINDSTONE_TEST_WEB_STUB="${CMAKE_SOURCE_DIR}/tests/web/stub.html"
  MINDSTONE_TEST_PROJECT="${CMAKE_SOURCE_DIR}/tests/bundle_project")
add_test(NAME apk COMMAND test_apk)

add_executable(test_math tests/test_math.cpp)
target_link_libraries(test_math PRIVATE stone_core)
target_compile_options(test_math PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME math COMMAND test_math)

add_executable(test_audio tests/test_audio.cpp)
find_package(Threads REQUIRED)
target_link_libraries(test_audio PRIVATE stone_core Threads::Threads)
target_compile_options(test_audio PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME audio COMMAND test_audio)
add_test(NAME audio_record
         COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSCRIPT=${CMAKE_SOURCE_DIR}/tests/audio/tocar.ss
                 -DWORK=${CMAKE_BINARY_DIR}/audio_record.wav -P ${CMAKE_SOURCE_DIR}/tests/audio/record.cmake)
add_test(NAME audio_cripta
         COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSCRIPT=${CMAKE_SOURCE_DIR}/examples/cripta.ss
                 -DWORK=${CMAKE_BINARY_DIR}/audio_cripta.wav -P ${CMAKE_SOURCE_DIR}/tests/audio/exemplo.cmake)
add_test(NAME audio_build
         COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSOURCE=${CMAKE_SOURCE_DIR}/tests/audio
                 -DWORK=${CMAKE_BINARY_DIR}/audio_build -DEXE=${CMAKE_EXECUTABLE_SUFFIX}
                 -P ${CMAKE_SOURCE_DIR}/tests/audio/build.cmake)
if(MINDSTONE_WINDOW)
  add_test(NAME audio_output
           COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSOURCE=${CMAKE_SOURCE_DIR}/tests/audio
                   -DWORK=${CMAKE_BINARY_DIR}/audio_output.raw -P ${CMAKE_SOURCE_DIR}/tests/audio/output.cmake)
endif()

add_executable(test_lua tests/test_lua.cpp)
target_link_libraries(test_lua PRIVATE stone_core)
target_compile_options(test_lua PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME lua COMMAND test_lua)

if(MINDSTONE_BUILD_GIT)
  find_program(GIT_PROGRAM git REQUIRED)
  add_executable(test_git tests/test_git.cpp)
  target_link_libraries(test_git PRIVATE stone_git)
  target_compile_options(test_git PRIVATE ${MINDSTONE_WARNINGS})
  add_test(NAME git COMMAND test_git)
  # What it writes, read by git itself, and the other way around.
  add_test(NAME git_interop COMMAND test_git --with ${GIT_PROGRAM})
  add_executable(test_git_remote tests/test_git_remote.cpp)
  target_link_libraries(test_git_remote PRIVATE stone_git)
  target_compile_options(test_git_remote PRIVATE ${MINDSTONE_WARNINGS})
  add_test(NAME git_remote COMMAND test_git_remote ${GIT_PROGRAM})
endif()
# The markdown package, the manual and the examples, checked against the interpreter.
foreach(t markdown docs examples)
  add_executable(test_${t} tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE stone_core)
  target_compile_options(test_${t} PRIVATE ${MINDSTONE_WARNINGS})
  target_compile_definitions(test_${t} PRIVATE MINDSTONE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  if(MSVC)  # file names in UTF-8, as in mindstone.exe
    target_sources(test_${t} PRIVATE windows/mindstone.manifest)
  endif()
  add_test(NAME ${t} COMMAND test_${t})
endforeach()
add_executable(test_http tests/test_http.cpp)
target_link_libraries(test_http PRIVATE stone_core)
target_compile_options(test_http PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME http COMMAND test_http)
add_executable(fake_curl tests/http/fake_curl.cpp)
add_executable(test_http_curl tests/test_http_curl.cpp)
target_link_libraries(test_http_curl PRIVATE stone_cli)
target_compile_options(test_http_curl PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME http_curl COMMAND test_http_curl $<TARGET_FILE:fake_curl>)
# It counts what is left in the temporary folder: one of its own.
set(HTTP_CURL_TMP ${CMAKE_CURRENT_BINARY_DIR}/http_curl_tmp)
file(MAKE_DIRECTORY ${HTTP_CURL_TMP})
set_tests_properties(http_curl PROPERTIES ENVIRONMENT "TMPDIR=${HTTP_CURL_TMP};TMP=${HTTP_CURL_TMP};TEMP=${HTTP_CURL_TMP}")
# With the real one. Windows' curl trusts only the system's certificates.
find_program(PYTHON3 python3)
find_program(OPENSSL openssl)
find_program(CURL curl)
if(PYTHON3 AND OPENSSL AND CURL AND UNIX AND NOT APPLE)
  add_test(NAME http_site COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/http
    -DWORK=${CMAKE_CURRENT_BINARY_DIR}/http_site -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/http/run.cmake)
endif()
if(PYTHON3)
  add_test(NAME freedoom_tool COMMAND ${PYTHON3} ${CMAKE_SOURCE_DIR}/tests/test_freedoom.py)
endif()
add_executable(test_json tests/test_json.cpp)
target_link_libraries(test_json PRIVATE stone_core)
target_compile_options(test_json PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME json COMMAND test_json)
add_executable(test_image tests/test_image.cpp)
target_link_libraries(test_image PRIVATE stone_build)
target_compile_options(test_image PRIVATE ${MINDSTONE_WARNINGS})
target_compile_definitions(test_image PRIVATE MINDSTONE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME image COMMAND test_image)
add_test(NAME image_command
         COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSOURCE=${CMAKE_SOURCE_DIR}/tests/image
                 -DWORK=${CMAKE_BINARY_DIR}/image_command -P ${CMAKE_SOURCE_DIR}/tests/image/comando.cmake)
# The site, on a wide screen and on a phone, and its animations.
foreach(l pt en es ru)
  add_test(NAME site_wide_${l} COMMAND test_docs 160 ${l})
  add_test(NAME site_phone_${l} COMMAND test_docs 48 ${l})
endforeach()
add_test(NAME site_languages COMMAND test_docs idiomas)
add_test(NAME site_art_wide COMMAND test_docs arte 92)
add_test(NAME site_art_phone COMMAND test_docs arte 36)

add_executable(test_packages tests/test_packages.cpp)
target_link_libraries(test_packages PRIVATE stone_core)
target_compile_options(test_packages PRIVATE ${MINDSTONE_WARNINGS})
add_test(NAME packages COMMAND test_packages)
add_test(NAME pkg_registry
         COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSRC=${CMAKE_SOURCE_DIR}
                 -DWORK=${CMAKE_BINARY_DIR}/pkg-registry -DEXE=${CMAKE_EXECUTABLE_SUFFIX} -P ${CMAKE_SOURCE_DIR}/tests/pkg/registry.cmake)
set_tests_properties(pkg_registry PROPERTIES ENVIRONMENT "XDG_DATA_HOME=${CMAKE_BINARY_DIR}/test-data;LOCALAPPDATA=${CMAKE_BINARY_DIR}/test-data")

# Every sample script must parse without errors.
file(GLOB SAMPLE_SCRIPTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/scripts/*.stone)
foreach(script ${SAMPLE_SCRIPTS})
  get_filename_component(name ${script} NAME_WE)
  add_test(NAME script_${name} COMMAND mindstone --check ${script})
endforeach()

# The examples must run without runtime errors.
foreach(example hello snake cripta ilha sons piano blocos freedoom/main)
  add_test(NAME example_${example}
           COMMAND mindstone --no-storage --seed 3 --frames 300 --press 20:down --press 60:left --press 100:primary
                   ${CMAKE_SOURCE_DIR}/examples/${example}.ss)
endforeach()

# mindstone build: pack a game with imports, then run the executable from
# another folder, where only the packed copies of the scripts can be found.
add_test(NAME bundle_build
         COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/main.ss --name "Teste" --terminal
                 -o ${CMAKE_BINARY_DIR}/bundle_game${CMAKE_EXECUTABLE_SUFFIX})
set_tests_properties(bundle_build PROPERTIES FIXTURES_SETUP bundle PASS_REGULAR_EXPRESSION "lib/Ajudante.ss.*calc.lua|calc.lua.*lib/Ajudante.ss")
add_test(NAME bundle_run COMMAND ${CMAKE_BINARY_DIR}/bundle_game${CMAKE_EXECUTABLE_SUFFIX} --no-storage --frames 3)
set_tests_properties(bundle_run PROPERTIES FIXTURES_REQUIRED bundle WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                     PASS_REGULAR_EXPRESSION "ok 42 ajudante 3 lua 5")
# --add packs text files, and the game reads them from itself.
add_test(NAME bundle_add_build
         COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/arquivos.ss --terminal --add textos
                 -o ${CMAKE_BINARY_DIR}/bundle_add${CMAKE_EXECUTABLE_SUFFIX})
set_tests_properties(bundle_add_build PROPERTIES FIXTURES_SETUP bundle_add)
add_test(NAME bundle_add_run COMMAND ${CMAKE_BINARY_DIR}/bundle_add${CMAKE_EXECUTABLE_SUFFIX} --no-storage --frames 2)
set_tests_properties(bundle_add_run PROPERTIES FIXTURES_REQUIRED bundle_add WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                     PASS_REGULAR_EXPRESSION "um dois false")
add_test(NAME bundle_rejects_options COMMAND ${CMAKE_BINARY_DIR}/bundle_game${CMAKE_EXECUTABLE_SUFFIX} --check outro.ss)
set_tests_properties(bundle_rejects_options PROPERTIES FIXTURES_REQUIRED bundle WILL_FAIL TRUE)
add_test(NAME text_programs
         COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSOURCE=${CMAKE_SOURCE_DIR}/tests/text
                 -DWORK=${CMAKE_BINARY_DIR}/text_programs -DEXE=${CMAKE_EXECUTABLE_SUFFIX} -P ${CMAKE_SOURCE_DIR}/tests/text/run.cmake)

# The macOS app layout (any runtime with --app): the game goes in
# Contents/Resources and the program next to it finds it.
if(NOT WIN32)
  add_test(NAME bundle_app_build
           COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/main.ss --name "Teste App" --app
                   -o ${CMAKE_BINARY_DIR}/bundle_app.app)
  set_tests_properties(bundle_app_build PROPERTIES FIXTURES_SETUP bundle_app PASS_REGULAR_EXPRESSION "App \"Teste App\"")
  add_test(NAME bundle_app_run COMMAND ${CMAKE_BINARY_DIR}/bundle_app.app/Contents/MacOS/bundle_app --no-storage --frames 3)
  set_tests_properties(bundle_app_run PROPERTIES FIXTURES_REQUIRED bundle_app PASS_REGULAR_EXPRESSION "ok 42 ajudante 3 lua 5")
endif()

# An Android game from the stand-in runtime APK (tests/android). The default
# signing key is created in the build folder, not in the user's data folder.
add_test(NAME bundle_apk_build
         COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/main.ss --name "Teste Android"
                 --runtime ${CMAKE_SOURCE_DIR}/tests/android/runtime.apk -o ${CMAKE_BINARY_DIR}/bundle_game.apk)
set_tests_properties(bundle_apk_build PROPERTIES
                     ENVIRONMENT "XDG_DATA_HOME=${CMAKE_BINARY_DIR}/test-data;LOCALAPPDATA=${CMAKE_BINARY_DIR}/test-data"
                     PASS_REGULAR_EXPRESSION "App Android \"Teste Android\" \\(io.github.mindstone.game.teste_android")
add_test(NAME bundle_apk_bad_package
         COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/main.ss --package jogo --key nenhuma.pem
                 --runtime ${CMAKE_SOURCE_DIR}/tests/android/runtime.apk -o ${CMAKE_BINARY_DIR}/bad.apk)
set_tests_properties(bundle_apk_bad_package PROPERTIES WILL_FAIL TRUE)

# A web page from a stand-in for mindstone-web.html (tests/web): the game is
# written into the page; CI runs the real page in a browser.
add_test(NAME bundle_web_build
         COMMAND mindstone build ${CMAKE_SOURCE_DIR}/tests/bundle/main.ss --name "Teste <Web>"
                 --runtime ${CMAKE_SOURCE_DIR}/tests/web/stub.html -o ${CMAKE_BINARY_DIR}/bundle_game.html)
set_tests_properties(bundle_web_build PROPERTIES FIXTURES_SETUP bundle_web
                     PASS_REGULAR_EXPRESSION "Página web \"Teste <Web>\"")
add_test(NAME bundle_web_title
         COMMAND ${CMAKE_COMMAND} -DFILE=${CMAKE_BINARY_DIR}/bundle_game.html
                 "-DEXPECT=<title>Teste &lt;Web&gt;</title>" -P ${CMAKE_SOURCE_DIR}/tests/web/expect.cmake)
set_tests_properties(bundle_web_title PROPERTIES FIXTURES_REQUIRED bundle_web)

# The window runtime, drawn without a display or GPU by SDL's dummy
# driver and software renderer. The sound goes to a dummy too: ALSA keeps its
# settings until the end where there is no sound card, a leak to ASan
# (audio_output tests the sound).
if(MINDSTONE_WINDOW)
  add_test(NAME window_cripta
           COMMAND mindstone --window --no-storage --seed 3 --frames 30 --screenshot ${CMAKE_BINARY_DIR}/window_cripta.bmp
                   ${CMAKE_SOURCE_DIR}/examples/cripta.ss)
  set_tests_properties(window_cripta PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_FRAMEBUFFER_ACCELERATION=0" FIXTURES_SETUP window_shot)
  add_test(NAME window_image
           COMMAND mindstone --window --no-storage --frames 3 --screenshot ${CMAKE_BINARY_DIR}/window_image.bmp
                   ${CMAKE_SOURCE_DIR}/tests/image/quadrados.ss)
  set_tests_properties(window_image PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_FRAMEBUFFER_ACCELERATION=0" FIXTURES_SETUP window_image)
  add_test(NAME window_image_dots COMMAND test_image --screenshot ${CMAKE_BINARY_DIR}/window_image.bmp)
  set_tests_properties(window_image_dots PROPERTIES FIXTURES_REQUIRED window_image)
  add_test(NAME window_screenshot COMMAND ${CMAKE_COMMAND} -E sha256sum ${CMAKE_BINARY_DIR}/window_cripta.bmp)
  set_tests_properties(window_screenshot PROPERTIES FIXTURES_REQUIRED window_shot)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")  # where the dialog is a program, and so can be another
    add_test(NAME window_export
             COMMAND ${CMAKE_COMMAND} -DMINDSTONE=$<TARGET_FILE:mindstone> -DSOURCE=${CMAKE_SOURCE_DIR}/tests/audio
                     -DWORK=${CMAKE_BINARY_DIR}/window_export -P ${CMAKE_SOURCE_DIR}/tests/audio/export.cmake)
    set_tests_properties(window_export PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_FRAMEBUFFER_ACCELERATION=0;SDL_FILE_DIALOG_DRIVER=zenity")
  endif()
endif()
