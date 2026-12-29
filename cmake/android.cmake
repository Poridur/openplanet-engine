# OpenPlanet Engine - Android build (included from CMakeLists.txt if ANDROID)
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
#
# Normally driven by Gradle (android/, see docs/ANDROID.md), which passes the NDK toolchain
# and OPENPLANET_SDL3_SOURCE. SDL3 is built from source as libSDL3.so (the Java side
# org.libsdl.app loads it); the engine itself becomes libmain.so (SDLActivity calls SDL_main).

set(OPENPLANET_SDL3_SOURCE "" CACHE PATH "SDL3 source tree (release tarball) built as part of the Android app")
# tools/tests are desktop programs
set(OPENPLANET_BUILD_TESTS OFF CACHE BOOL "Build tools/tests" FORCE)

if(NOT OPENPLANET_SDL3_SOURCE OR NOT EXISTS "${OPENPLANET_SDL3_SOURCE}/CMakeLists.txt")
  message(FATAL_ERROR "Android: set OPENPLANET_SDL3_SOURCE to an SDL3 source tree (got '${OPENPLANET_SDL3_SOURCE}')")
endif()
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${OPENPLANET_SDL3_SOURCE}" "${CMAKE_BINARY_DIR}/SDL3" EXCLUDE_FROM_ALL)
