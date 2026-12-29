# OpenPlanet Engine - standalone test of the software graphics layer (CStdDDraw)
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
#
# Built by default, runs in ctest (dummy video and audio); standalone:
# Run:   gfx_test <output dir> [<dir with extracted Graphics.c4g bitmaps>]

add_executable(gfx_test
  ${CMAKE_CURRENT_LIST_DIR}/gfx_test.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/StdDDraw.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/StdSurface.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/StdFacet.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/StdFont.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/Bitmap256.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/CStdFile.cpp
  ${CMAKE_SOURCE_DIR}/port/src/StdDDrawSoft.cpp
  ${CMAKE_SOURCE_DIR}/port/src/StdFontTT.cpp
  ${CMAKE_SOURCE_DIR}/port/src/PlatformWindow.cpp
  ${CMAKE_SOURCE_DIR}/port/src/PlatformTime.cpp
  ${CMAKE_SOURCE_DIR}/port/src/PlatformFile.cpp
  ${CMAKE_SOURCE_DIR}/port/src/PlatformRegistry.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/Standard.cpp
  ${CMAKE_SOURCE_DIR}/standard/src/StdFile.cpp
  ${CMAKE_SOURCE_DIR}/port/src/PortMath.cpp
  ${ZLIB_SOURCES}
)
target_include_directories(gfx_test PRIVATE
  ${CMAKE_SOURCE_DIR}/port/include
  ${CMAKE_SOURCE_DIR}/standard/inc
  ${CMAKE_SOURCE_DIR}/standard/unibase
  ${CMAKE_SOURCE_DIR}/port/generated
  ${CMAKE_SOURCE_DIR}/standard/zlib)
target_link_libraries(gfx_test PRIVATE SDL3::SDL3)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(gfx_test PRIVATE
    -Wno-invalid-source-encoding -Wno-write-strings -Wno-writable-strings
    -Wno-deprecated-declarations -Wno-parentheses -Wno-dangling-else)
endif()

if(OPENPLANET_BUILD_TESTS)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/gfx_test_out)
  add_test(NAME gfx_test COMMAND gfx_test ${CMAKE_BINARY_DIR}/gfx_test_out)
  set_tests_properties(gfx_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
endif()
