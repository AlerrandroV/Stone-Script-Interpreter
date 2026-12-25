cmake_minimum_required(VERSION 3.22)
project(mindstone_android LANGUAGES C CXX)

# Only the JNI functions (JNIEXPORT) need to be visible: hiding the rest
# makes the library smaller.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# The interpreter core and `mindstone build` from the repository root,
# without the terminal tool.
set(MINDSTONE_BUILD_CLI OFF CACHE BOOL "" FORCE)

# The history of projects. Only libgit2 is in C here: made small, and what
# the app does not call is dropped by the linker below.
set(MINDSTONE_BUILD_GIT ON CACHE BOOL "" FORCE)
string(APPEND CMAKE_C_FLAGS " -w -ffunction-sections -fdata-sections -fvisibility=hidden")
foreach(config RELEASE RELWITHDEBINFO)
  string(REPLACE "-O2" "-Oz" CMAKE_C_FLAGS_${config} "${CMAKE_C_FLAGS_${config}}")
endforeach()
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../.. mindstone_core)

# engine_jni.cpp is the player, which the games made here have too.
set(PLAYER ${CMAKE_CURRENT_SOURCE_DIR}/../../../../player/cpp)
include_directories(${PLAYER})

add_library(mindstone_jni SHARED ${PLAYER}/engine_jni.cpp tools_jni.cpp)
target_link_libraries(mindstone_jni PRIVATE stone_build stone_core log)
target_compile_options(mindstone_jni PRIVATE -Wall -Wextra)

add_library(mindstone_git SHARED git_jni.cpp)
target_link_libraries(mindstone_git PRIVATE stone_git stone_core)
target_compile_options(mindstone_git PRIVATE -Wall -Wextra)
target_link_options(mindstone_git PRIVATE -Wl,--gc-sections -Wl,--exclude-libs,ALL)
