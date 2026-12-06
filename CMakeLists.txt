# twneo - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(twneo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.13.0 REQUIRED CONFIG)
endif ()
rexglue_project(twneo OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(TWNEO_HOST_SOURCES src/twneo_hooks.cpp src/twneo_menu.cpp src/twneo_menu_lang.cpp src/twneo_mods.cpp src/twneo_pacing.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(twneo_common OBJECT ${TWNEO_HOST_SOURCES})
rexglue_setup_host_library(twneo_common)

# LZX decoder from libmspack (LGPL-2.1, see thirdparty/libmspack/COPYING.LIB), used to
# extract textures from the .PACK archives.
add_library(twneo_lzx STATIC thirdparty/libmspack/lzxd.c)
target_include_directories(twneo_lzx PUBLIC thirdparty/libmspack)
set_target_properties(twneo_lzx PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(twneo_common PRIVATE twneo_lzx)
target_include_directories(twneo_common PRIVATE thirdparty/stb)

if (WIN32)
  enable_language(RC)
  add_executable(twneo WIN32 src/main.cpp src/twneo.rc)
else ()
  add_executable(twneo src/main.cpp)
endif ()

rexglue_setup_target(twneo)
target_link_libraries(twneo PRIVATE twneo_common)
