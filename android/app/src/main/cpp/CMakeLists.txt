cmake_minimum_required(VERSION 3.22)
project(mindstone_android LANGUAGES CXX)

# Only the JNI functions (JNIEXPORT) need to be visible: hiding the rest
# makes the library smaller.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# The interpreter core and `mindstone build` from the repository root,
# without the terminal tool.
set(MINDSTONE_BUILD_CLI OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../.. mindstone_core)

add_library(mindstone_jni SHARED mindstone_jni.cpp)
target_link_libraries(mindstone_jni PRIVATE stone_build stone_core log)
target_compile_options(mindstone_jni PRIVATE -Wall -Wextra)
