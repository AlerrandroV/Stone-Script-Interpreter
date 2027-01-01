# proot: runs the Linux of the terminal (Linux.kt) without root. It and its
# loader are programs, not libraries: they are named lib*.so because that is
# what Android puts in the only folder an app may run programs from.
# The same as its own src/GNUmakefile, which needs make, gawk and git.
# build.gradle.kts downloads PROOT_SOURCE and TALLOC_SOURCE, and has the versions.
set(SRC ${PROOT_SOURCE}/src)

if(ANDROID_ABI STREQUAL arm64-v8a)
  set(loader_address 0x5400000000)
elseif(ANDROID_ABI STREQUAL armeabi-v7a)
  set(loader_address 0x20000000)
elseif(ANDROID_ABI STREQUAL x86_64)
  set(loader_address 0x600000000000)
else()
  set(loader_address 0xa0000000)
endif()
# LOADER_ADDRESS in arch.h, or proot would look for the loader elsewhere.
file(READ ${SRC}/arch.h arch)
if(NOT arch MATCHES "LOADER_ADDRESS +${loader_address}\n")
  message(FATAL_ERROR "proot: the loader's address changed in arch.h")
endif()

# What GNUmakefile tests for: every Android since 6 has both.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/include/build.h "#define HAVE_PROCESS_VM\n#define HAVE_SECCOMP_FILTER\n")

enable_language(ASM)
set(CMAKE_C_STANDARD 11)  # libgit2 asks for plain C99, and proot is in GNU's C
set(CMAKE_C_EXTENSIONS ON)
set(flags -w -Oz -D_FILE_OFFSET_BITS=64 -D_GNU_SOURCE)

# Put in the memory of each program before it starts, at a fixed address and without any library.
add_executable(proot_loader ${SRC}/loader/loader.c ${SRC}/loader/assembly.S)
target_compile_options(proot_loader PRIVATE ${flags} -fPIC -ffreestanding -fno-stack-protector)
target_include_directories(proot_loader PRIVATE ${SRC})
if(ANDROID_ABI STREQUAL x86)
  target_compile_options(proot_loader PRIVATE -mregparm=3)  # LOADER_ARCH_CFLAGS in arch.h
endif()
target_link_options(proot_loader PRIVATE -static -nostdlib -no-pie -Wl,--build-id=none,-Ttext=${loader_address},--rosegment,--no-gc-sections,-z,noexecstack)
set_target_properties(proot_loader PROPERTIES LINK_LIBRARIES "" POSITION_INDEPENDENT_CODE OFF)

# The only change to it. Android refuses hard links, and proot makes each one
# out of symbolic links and a hidden file. Alpine's packages need them, but in
# a project they would stay there, and the app does not follow links: the file
# would be gone from it. So outside Alpine's own files they are refused, as
# Android does, and programs such as git have another way.
set(links ${SRC}/extension/link2symlink/link2symlink.c)
file(READ ${links} code)
set(place "	/* Sanity check: directories can't be linked.  */\n")
string(FIND "${code}" "${place}" found)
if(found EQUAL -1)
  message(FATAL_ERROR "proot: link2symlink.c changed")
endif()
string(REPLACE "${place}" "	/* MindStone, 2027-01-01: not in the folders bound from the host.  */
	if (compare_paths(get_root(tracee), original) != PATH1_IS_PREFIX
	    || compare_paths(get_root(tracee), link) != PATH1_IS_PREFIX)
		return -EPERM;

${place}" code "#include \"path/binding.h\"\n${code}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/link2symlink.c "${code}")

file(GLOB_RECURSE proot_sources CONFIGURE_DEPENDS ${SRC}/cli/*.c ${SRC}/execve/*.c ${SRC}/path/*.c ${SRC}/ptrace/*.c
  ${SRC}/syscall/*.c ${SRC}/tracee/*.c ${SRC}/extension/*.c)
list(REMOVE_ITEM proot_sources ${links})
add_executable(proot ${proot_sources} ${CMAKE_CURRENT_BINARY_DIR}/link2symlink.c ${TALLOC_SOURCE}/talloc.c)
if(ANDROID_ABI STREQUAL arm64-v8a)
  # Where a part of the loader ended up.
  add_custom_command(OUTPUT loader-info.c
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DLOADER=$<TARGET_FILE:proot_loader> -P ${CMAKE_CURRENT_SOURCE_DIR}/loader-info.cmake
    DEPENDS proot_loader loader-info.cmake)
  target_sources(proot PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/loader-info.c)
endif()
target_compile_options(proot PRIVATE ${flags})
# PROOT_UNBUNDLE_LOADER: where the loader is comes from $PROOT_LOADER. ARG_MAX: Android's headers have none.
target_compile_definitions(proot PRIVATE PROOT_UNBUNDLE_LOADER="/nowhere" ARG_MAX=131072 VERSION="5.1.107.107")
target_include_directories(proot PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include ${SRC} ${CMAKE_CURRENT_SOURCE_DIR} ${TALLOC_SOURCE})
target_link_options(proot PRIVATE -Wl,--gc-sections -Wl,-z,noexecstack)
add_dependencies(proot proot_loader)

# `mindstone` and `git` in there. Static: Android's libraries are not inside.
add_executable(mindstone_command mindstone.c)
target_compile_options(mindstone_command PRIVATE -Wall -Wextra -Oz)
target_link_options(mindstone_command PRIVATE -static -Wl,--gc-sections)

set_target_properties(proot proot_loader mindstone_command PROPERTIES PREFIX lib SUFFIX .so)
if(CMAKE_LIBRARY_OUTPUT_DIRECTORY)
  set_target_properties(proot proot_loader mindstone_command PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_LIBRARY_OUTPUT_DIRECTORY})
endif()
