cmake_minimum_required(VERSION 3.22)
project(mindstone_game LANGUAGES C CXX)

# The two engines of the games: libmindstone_jni.so without Lua and
# libmindstone_lua.so with it. `mindstone build` puts one of them in each
# game, always as libmindstone_jni.so. Everything here is for size, except
# -O2: with -Oz a game runs at almost half the speed.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
add_compile_options(-flto -ffunction-sections -fdata-sections)
# Packed relocations: Android reads them since 6.0 (API 23).
add_link_options(-flto -Wl,--pack-dyn-relocs=android -Wl,--gc-sections -Wl,--icf=safe -Wl,--exclude-libs,ALL
  "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/exports.map")

set(MINDSTONE_BUILD_CLI OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../.. mindstone_core EXCLUDE_FROM_ALL)

# What runs once, or little in each frame, can be small instead of fast.
set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../src)
set_source_files_properties(
  ${CORE}/source.cpp ${CORE}/lexer.cpp ${CORE}/parser.cpp ${CORE}/bundle_format.cpp ${CORE}/crypto.cpp
  ${CORE}/audio_library.cpp ${CORE}/file_library.cpp ${CORE}/image.cpp ${CORE}/json_library.cpp ${CORE}/storage.cpp ${CORE}/ui.cpp
  TARGET_DIRECTORY stone_core PROPERTIES COMPILE_OPTIONS -Oz)
# In Lua, the compiler and the libraries of files, dates and errors. The machine
# (lvm.c, ldo.c, lgc.c, ltable.c...) and the texts stay fast.
set(LUA ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../third_party/lua/src)
set_source_files_properties(
  ${LUA}/lauxlib.c ${LUA}/lcode.c ${LUA}/lcorolib.c ${LUA}/ldblib.c ${LUA}/ldebug.c ${LUA}/ldump.c ${LUA}/linit.c
  ${LUA}/liolib.c ${LUA}/llex.c ${LUA}/loadlib.c ${LUA}/loslib.c ${LUA}/lparser.c ${LUA}/lundump.c ${LUA}/lutf8lib.c
  TARGET_DIRECTORY stone_lua PROPERTIES COMPILE_OPTIONS -Oz)

set(PLAYER ${CMAKE_CURRENT_SOURCE_DIR}/../../../../player/cpp)
# no_lua.cpp comes before stone_core, so its lua_bridge.cpp is never needed.
# If the engine starts to need more of it, the names clash here.
add_library(mindstone_jni SHARED ${PLAYER}/engine_jni.cpp no_demangle.cpp no_lua.cpp)
add_library(mindstone_lua SHARED ${PLAYER}/engine_jni.cpp no_demangle.cpp)
foreach(engine mindstone_jni mindstone_lua)
  target_link_libraries(${engine} PRIVATE stone_core log)
  target_compile_options(${engine} PRIVATE -Wall -Wextra)
  set_property(TARGET ${engine} APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/exports.map)
endforeach()
