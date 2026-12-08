# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) 2026 The tlsr8258-outlet-firmware authors.
# The TLSR8258 outlet firmware.
#
#   cmake -G Ninja -S . -B build/cmake
#   cmake --build build/cmake
#
# Output: build/cmake/firmware.{elf,map,bin,hex}, and the libraries as
# build/cmake/external/<name>/<archive>.a. The Telink SDK sources are in
# external/SDK; the other libraries are git submodules in external/.
# Machine-specific paths come from environment.txt (see environment.example.txt).
cmake_minimum_required(VERSION 3.20)

# The libraries and the build kit, and how this firmware builds them.
set(TC32_COMMON_DIR "${CMAKE_CURRENT_LIST_DIR}/external/tc32-common")
set(LIBDRV_DIR "${CMAKE_CURRENT_LIST_DIR}/external/libdrv")
set(TC32_COMPILE_FLAGS_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/compile_flags.txt")
set(TELINK_SDK_WEAKEN_SYMBOLS_FILE "${CMAKE_CURRENT_LIST_DIR}/src/sdk_overrides/overridden_symbols.txt")
foreach(_sub tc32-common libzb libdrv libsoftfp)
  if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/external/${_sub}/CMakeLists.txt"
     AND NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/external/${_sub}/cmake")
    message(FATAL_ERROR "external/${_sub} is empty: run `git submodule update --init`.")
  endif()
endforeach()

set(CMAKE_TOOLCHAIN_FILE "${TC32_COMMON_DIR}/cmake/tc32-toolchain.cmake")
project(firmware C ASM)
include("${TC32_COMMON_DIR}/cmake/tc32-common.cmake")

add_subdirectory(external/SDK)
add_subdirectory(external/libzb)
add_subdirectory(external/libdrv)
add_subdirectory(external/libsoftfp)

file(GLOB FIRMWARE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_LIST_DIR}/src/app/*.c"
  "${CMAKE_CURRENT_LIST_DIR}/src/sdk_overrides/*.c")

add_executable(firmware ${FIRMWARE_SOURCES})
set_target_properties(firmware PROPERTIES
  SUFFIX ".elf"
  LINK_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/linker/firmware.ld")
target_compile_options(firmware PRIVATE ${TC32_COMPILE_OPTIONS})
# src/sdk_overrides replaces SDK functions, so it reads SDK headers too.
target_include_directories(firmware PRIVATE
  src/include
  $<TARGET_PROPERTY:libzb,INTERFACE_INCLUDE_DIRECTORIES>
  $<TARGET_PROPERTY:libdrv,INTERFACE_INCLUDE_DIRECTORIES>
  "${TC32_COMMON_DIR}/include"
  $<TARGET_PROPERTY:sdk,INTERFACE_INCLUDE_DIRECTORIES>)

# The whole SDK library goes in, as loose objects would; the stack libraries
# call one another and the firmware, so they are searched as a group.
target_link_options(firmware PRIVATE
  --gc-sections --emit-relocs
  -T "${CMAKE_CURRENT_LIST_DIR}/linker/firmware.ld"
  "-Map=${CMAKE_CURRENT_BINARY_DIR}/firmware.map")
target_link_libraries(firmware PRIVATE
  --whole-archive sdk --no-whole-archive
  --start-group libzb libdrv libsoftfp --end-group)

add_custom_command(TARGET firmware POST_BUILD
  COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/tools/postlink.py"
          "--toolchain-dir=${TC32_TOOLCHAIN_DIR}" "--runtime-dir=${TC32_RUNTIME_DIR}"
          --elf "$<TARGET_FILE:firmware>"
          --expect "${CMAKE_CURRENT_LIST_DIR}/firmware.sha256"
  BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/firmware.bin" "${CMAKE_CURRENT_BINARY_DIR}/firmware.hex"
  VERBATIM)
