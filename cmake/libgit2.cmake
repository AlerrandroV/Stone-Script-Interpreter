# libgit2, for the project history in the Android IDE: built from source,
# static, without network access. The Android build hands over the source it
# has already downloaded (FETCHCONTENT_SOURCE_DIR_LIBGIT2).
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

if(POLICY CMP0169)
  cmake_policy(SET CMP0169 OLD)  # FetchContent_Populate: EXCLUDE_FROM_ALL needs a newer CMake otherwise
endif()

foreach(option BUILD_SHARED_LIBS BUILD_TESTS BUILD_CLI USE_GSSAPI USE_NTLMCLIENT USE_ICONV)
  set(${option} OFF CACHE BOOL "" FORCE)
endforeach()
set(USE_HTTPS OFF CACHE STRING "" FORCE)
set(USE_SSH OFF CACHE STRING "" FORCE)
set(USE_SHA1 CollisionDetection CACHE STRING "" FORCE)
set(USE_SHA256 Builtin CACHE STRING "" FORCE)
if(ANDROID)
  set(REGEX_BACKEND regcomp CACHE STRING "" FORCE)  # Android's own: 0.3 MB less for each kind of processor
else()
  set(REGEX_BACKEND builtin CACHE STRING "" FORCE)
endif()
set(USE_BUNDLED_ZLIB ON CACHE STRING "" FORCE)

FetchContent_Declare(libgit2
  URL https://github.com/libgit2/libgit2/archive/refs/tags/v1.9.6.tar.gz
  URL_HASH SHA256=a88a42a4ea9bdab7aa8686eead3bf7d9c6dd74529caca16ab22eaa92433d31d9)
FetchContent_GetProperties(libgit2)
if(NOT libgit2_POPULATED)
  FetchContent_Populate(libgit2)
  # Not part of "all": only what stone_git uses is built, and nothing is installed.
  add_subdirectory(${libgit2_SOURCE_DIR} ${libgit2_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()
