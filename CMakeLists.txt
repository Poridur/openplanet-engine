cmake_minimum_required(VERSION 3.24)
project(OpenPlanetEngine VERSION 4.90.0 LANGUAGES C CXX)

# without a build type CMake compiles unoptimized and without NDEBUG: default to Release
# (unoptimized Windows builds were also flagged by a virus scanner heuristic)
get_property(_op_multi GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CMAKE_BUILD_TYPE AND NOT _op_multi)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
if(WIN32)
  enable_language(RC) # icon and version information of openplanet.exe
endif()
if(APPLE)
  enable_language(OBJCXX) # port/src/HttpsApple.mm (NSURLSession)
endif()

# OpenPlanet Engine - a port of the Clonk Planet 4.65 engine (RedWolf Design).
# Version numbering follows the original readme: offspin engines use 4.90-4.99.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# iOS / iPadOS: SDL3 from source, app bundle (cmake/ios.cmake, docs/IOS.md)
if(IOS)
  include(cmake/ios.cmake)
endif()
# Android: SDL3 from source (shared), the engine is libmain.so (cmake/android.cmake, docs/ANDROID.md)
if(ANDROID)
  include(cmake/android.cmake)
endif()
if(NOT TARGET SDL3::SDL3)
  find_package(SDL3 REQUIRED CONFIG)
endif()
# port: the engine ships its own zlib (standard/zlib, 1.4 with three marked changes) because
# the group files carry the magic 1e 8c (the system zlib cannot open C4Group files).
file(GLOB ZLIB_SOURCES CONFIGURE_DEPENDS standard/zlib/*.c)
if(NOT WIN32)
  set_source_files_properties(${ZLIB_SOURCES} PROPERTIES COMPILE_DEFINITIONS HAVE_UNISTD_H) # as its configure does
endif()

file(GLOB STANDARD_SOURCES CONFIGURE_DEPENDS standard/src/*.cpp)
file(GLOB ENGINE_SOURCES CONFIGURE_DEPENDS engine/src/*.cpp)
file(GLOB PORT_SOURCES CONFIGURE_DEPENDS port/src/*.cpp port/src/frontend/*.cpp port/src/console/*.cpp)

# Win32-only parts of the original that are replaced by port/ code.
# C4Video (AVI recording) is replaced by port/src/DevModeStubs.cpp. The developer
# mode sources (C4Console, C4ToolsDlg, C4PropertyDlg, C4EditCursor) are built;
# their Win32 dialog parts are replaced by port/src/console (SDL3 + Dear ImGui).
set(EXCLUDED_ORIGINALS
  C4Video.cpp)
foreach(f IN LISTS EXCLUDED_ORIGINALS)
  list(FILTER ENGINE_SOURCES EXCLUDE REGEX "/${f}$")
  list(FILTER STANDARD_SOURCES EXCLUDE REGEX "/${f}$")
endforeach()

set(OPENPLANET_ALL_SOURCES
  ${PORT_SOURCES}
  ${STANDARD_SOURCES}
  ${ZLIB_SOURCES}
  ${ENGINE_SOURCES}
)
# HTTPS downloads through the system's TLS stack (port/include/PlatformHttps.h). The .cpp
# variants are in PORT_SOURCES and compile to nothing on the other platforms.
set(OPENPLANET_HTTPS_SOURCES port/src/HttpsWin.cpp port/src/HttpsCurl.cpp port/src/HttpsAndroid.cpp)
if(APPLE)
  list(APPEND OPENPLANET_HTTPS_SOURCES port/src/HttpsApple.mm)
  list(APPEND OPENPLANET_ALL_SOURCES port/src/HttpsApple.mm)
  set_source_files_properties(port/src/HttpsApple.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()
function(openplanet_link_https target)
  if(APPLE)
    target_link_libraries(${target} PRIVATE "-framework Foundation")
  elseif(WIN32)
    target_link_libraries(${target} PRIVATE winhttp)
  elseif(NOT ANDROID)
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
  endif()
endfunction()
if(ANDROID)
  # SDLActivity loads libmain.so and calls SDL_main
  add_library(openplanet SHARED ${OPENPLANET_ALL_SOURCES})
  set_target_properties(openplanet PROPERTIES OUTPUT_NAME main)
  target_link_libraries(openplanet PRIVATE log android)
  # the NDK makes -Wformat-security an error; the original code has sprintf(buf, LoadResStr(..))
  target_compile_options(openplanet PRIVATE -Wno-format-security)
else()
  add_executable(openplanet ${OPENPLANET_ALL_SOURCES})
endif()

target_include_directories(openplanet PRIVATE
  port/include
  port/generated
  standard/inc
  standard/unibase
  engine/inc
  engine/res
)

target_compile_definitions(openplanet PRIVATE C4ENGINE)
target_compile_definitions(openplanet PRIVATE PORT_HAVE_SDL)
# Deterministic simulation across platforms (network sync, replays)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  # -fsigned-char: char is signed on Win32/MSVC (original), unsigned on Linux arm64
  target_compile_options(openplanet PRIVATE -fwrapv -ffp-contract=off -fno-fast-math -fsigned-char)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86)$")
    target_compile_options(openplanet PRIVATE -msse2 -mfpmath=sse) # no x87 excess precision
  endif()
elseif(MSVC)
  target_compile_options(openplanet PRIVATE /fp:precise)
  # GUI program (cmake/Packaging.cmake) with main() instead of WinMain()
  target_link_options(openplanet PRIVATE /ENTRY:mainCRTStartup)
endif()
if(MSVC)
  # original sources are cp1252, new ones UTF-8 without BOM (never built with MSVC so far, see docs/HANDOFF.md)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE)
  set_property(SOURCE ${ENGINE_SOURCES} ${STANDARD_SOURCES} APPEND PROPERTY
    COMPILE_OPTIONS /source-charset:windows-1252 /execution-charset:windows-1252)
  set_property(SOURCE ${PORT_SOURCES} APPEND PROPERTY COMPILE_OPTIONS /utf-8)
endif()
target_link_libraries(openplanet PRIVATE SDL3::SDL3)

# Dear ImGui (developer mode UI, port/src/console): own target, own warnings/flags
add_library(openplanet_imgui STATIC
  port/third_party/imgui/imgui.cpp
  port/third_party/imgui/imgui_draw.cpp
  port/third_party/imgui/imgui_tables.cpp
  port/third_party/imgui/imgui_widgets.cpp
  port/third_party/imgui/backends/imgui_impl_sdl3.cpp
  port/third_party/imgui/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(openplanet_imgui PUBLIC port/third_party/imgui port/third_party/imgui/backends)
target_compile_definitions(openplanet_imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(openplanet_imgui PUBLIC SDL3::SDL3)
target_link_libraries(openplanet PRIVATE openplanet_imgui)
if(IOS)
  openplanet_ios_bundle(openplanet)
endif()
openplanet_link_https(openplanet)
if(WIN32)
  # Winsock for PlatformNet.cpp. MinGW: ship no extra runtime DLLs next to openplanet.exe.
  target_link_libraries(openplanet PRIVATE ws2_32)
  if(MINGW)
    target_link_options(openplanet PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
endif()

# Resource strings: port/generated/ResStrings.inc is generated from engine/res/engine.rc
# and checked in. "ninja resstrings" regenerates it, the check target runs with every build.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_custom_target(resstrings
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/port/scripts/gen_resstrings.py
            ${CMAKE_SOURCE_DIR}/engine/res/engine.rc ${CMAKE_SOURCE_DIR}/engine/res/resource.h
            ${CMAKE_SOURCE_DIR}/port/generated/ResStrings.inc
    COMMENT "Generating port/generated/ResStrings.inc")
  add_custom_target(check_resstrings ALL
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/port/scripts/gen_resstrings.py
            ${CMAKE_SOURCE_DIR}/engine/res/engine.rc ${CMAKE_SOURCE_DIR}/engine/res/resource.h
            ${CMAKE_SOURCE_DIR}/port/generated/ResStrings.inc --check
    COMMENT "Checking port/generated/ResStrings.inc")
endif()

# Engine font: port/generated/PixelFont.inc is generated from the pixel font
# port/res/fonts/OpenPlanetPixel.txt and checked in ("ninja pixelfont").
if(Python3_FOUND)
  add_custom_target(pixelfont
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/port/scripts/gen_pixelfont.py
            ${CMAKE_SOURCE_DIR}/port/res/fonts/OpenPlanetPixel.txt
            ${CMAKE_SOURCE_DIR}/port/generated/PixelFont.inc
    COMMENT "Generating port/generated/PixelFont.inc")
  add_custom_target(check_pixelfont ALL
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/port/scripts/gen_pixelfont.py
            ${CMAKE_SOURCE_DIR}/port/res/fonts/OpenPlanetPixel.txt
            ${CMAKE_SOURCE_DIR}/port/generated/PixelFont.inc --check
    COMMENT "Checking port/generated/PixelFont.inc")
endif()

# FreeType: hinted monochrome TrueType text. The default engine font is the system
# font "Comic Sans MS" rasterized like GDI (needs FreeType); without the font or without
# FreeType the built-in pixel font OpenPlanet Pixel is used (docs/PORTING.md, "Engine font").
# FreeType is built from source and linked statically (FreeType License, LICENSES/THIRD_PARTY.md),
# not needed (and not built) on iOS/Android, where no Comic Sans exists. Offline: falls back to
# a system FreeType, else the build goes on without it (pixel font only).
if(IOS OR ANDROID)
  set(_openplanet_ft_default OFF)
else()
  set(_openplanet_ft_default ON)
endif()
option(OPENPLANET_FREETYPE "Rasterize TrueType engine fonts with FreeType (Comic Sans MS)" ${_openplanet_ft_default})
option(OPENPLANET_SYSTEM_FREETYPE "Use the system FreeType instead of building the bundled one" OFF)
set(OPENPLANET_FREETYPE_VERSION "2.13.3")
set(OPENPLANET_FREETYPE_URL "https://github.com/freetype/freetype/archive/refs/tags/VER-2-13-3.tar.gz" CACHE STRING "FreeType source archive (SHA256 pinned)")
set(OPENPLANET_FREETYPE_SHA256 "bc5c898e4756d373e0d991bab053036c5eb2aa7c0d5c67e8662ddc6da40c4103")
set(OPENPLANET_FREETYPE_TARGET "")
if(OPENPLANET_FREETYPE)
  if(NOT OPENPLANET_SYSTEM_FREETYPE)
    set(_ft_dir "${CMAKE_BINARY_DIR}/_deps/freetype-${OPENPLANET_FREETYPE_VERSION}")
    set(_ft_tar "${CMAKE_BINARY_DIR}/_deps/freetype-${OPENPLANET_FREETYPE_VERSION}.tar.gz")
    if(NOT EXISTS "${_ft_dir}/src/base/ftbase.c")
      file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
      if(NOT EXISTS "${_ft_tar}")
        file(DOWNLOAD "${OPENPLANET_FREETYPE_URL}" "${_ft_tar}" STATUS _ft_status TLS_VERIFY ON)
        list(GET _ft_status 0 _ft_code)
        if(_ft_code EQUAL 0)
          file(SHA256 "${_ft_tar}" _ft_hash)
          if(NOT _ft_hash STREQUAL OPENPLANET_FREETYPE_SHA256)
            set(_ft_code 1)
            set(_ft_status "SHA256 mismatch")
          endif()
        endif()
        if(NOT _ft_code EQUAL 0)
          file(REMOVE "${_ft_tar}")
          message(WARNING "FreeType ${OPENPLANET_FREETYPE_VERSION} download failed (${_ft_status}), trying the system FreeType")
        endif()
      endif()
      if(EXISTS "${_ft_tar}")
        file(ARCHIVE_EXTRACT INPUT "${_ft_tar}" DESTINATION "${CMAKE_BINARY_DIR}/_deps/ft-extract"
             PATTERNS "*/include/*" "*/src/*")
        file(GLOB _ft_sub LIST_DIRECTORIES true "${CMAKE_BINARY_DIR}/_deps/ft-extract/freetype-*")
        list(GET _ft_sub 0 _ft_sub0)
        file(RENAME "${_ft_sub0}" "${_ft_dir}")
      endif()
    endif()
    if(EXISTS "${_ft_dir}/src/base/ftbase.c")
      # Own minimal build (FreeType's CMake would also run CPack): TrueType driver with
      # bytecode interpreter, auto-hinter, mono rasterizer; no png/harfbuzz/brotli/bzip2 (only
      # FreeType's own gzip code for WOFF, no external zlib).
      add_library(openplanet_freetype STATIC
        ${_ft_dir}/src/base/ftsystem.c ${_ft_dir}/src/base/ftinit.c ${_ft_dir}/src/base/ftdebug.c
        ${_ft_dir}/src/base/ftbase.c ${_ft_dir}/src/base/ftbbox.c ${_ft_dir}/src/base/ftglyph.c
        ${_ft_dir}/src/base/ftbitmap.c ${_ft_dir}/src/base/ftmm.c ${_ft_dir}/src/gzip/ftgzip.c ${_ft_dir}/src/truetype/truetype.c ${_ft_dir}/src/sfnt/sfnt.c
        ${_ft_dir}/src/psnames/psnames.c ${_ft_dir}/src/raster/raster.c ${_ft_dir}/src/autofit/autofit.c)
      target_include_directories(openplanet_freetype PRIVATE ${CMAKE_SOURCE_DIR}/port/third_party/freetype)
      target_include_directories(openplanet_freetype SYSTEM PUBLIC ${_ft_dir}/include)
      target_compile_definitions(openplanet_freetype PRIVATE FT2_BUILD_LIBRARY
        "FT_CONFIG_MODULES_H=<openplanet_ftmodule.h>")
      set_target_properties(openplanet_freetype PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
      if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(openplanet_freetype PRIVATE -w)
      endif()
      set(OPENPLANET_FREETYPE_TARGET openplanet_freetype)
    endif()
  endif()
  if(NOT OPENPLANET_FREETYPE_TARGET)
    find_package(Freetype QUIET)
    if(Freetype_FOUND OR FREETYPE_FOUND)
      set(OPENPLANET_FREETYPE_TARGET Freetype::Freetype)
    endif()
  endif()
  if(OPENPLANET_FREETYPE_TARGET)
    target_link_libraries(openplanet PRIVATE ${OPENPLANET_FREETYPE_TARGET})
    target_compile_definitions(openplanet PRIVATE OPENPLANET_HAVE_FREETYPE)
    message(STATUS "Engine font: FreeType (${OPENPLANET_FREETYPE_TARGET}), default Comic Sans MS when installed")
  else()
    message(WARNING "No FreeType available (offline?): building without it, the engine font is always the built-in pixel font OpenPlanet Pixel")
  endif()
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  # Original sources are cp1252 and pre-standard C++ (VC6).
  target_compile_options(openplanet PRIVATE
    -Wno-invalid-source-encoding -Wno-write-strings -Wno-writable-strings
    -Wno-deprecated-declarations)
endif()

# Offline audio test (no audio device needed): tools/tests/audio_test.cpp
add_executable(audio_test EXCLUDE_FROM_ALL
  tools/tests/audio_test.cpp port/src/PlatformAudio.cpp port/src/PlatformAudioMidi.cpp
  standard/src/DSoundX.cpp standard/src/Midi.cpp)
target_include_directories(audio_test PRIVATE port/include standard/inc)
target_link_libraries(audio_test PRIVATE SDL3::SDL3)
target_compile_options(audio_test PRIVATE -Wno-invalid-source-encoding)
# Tests (no SDL needed): ctest -R group_test, e.g. group_test game/ClonkPlanet
option(OPENPLANET_BUILD_TESTS "Build tools/tests" ON)
if(OPENPLANET_BUILD_TESTS)
  add_executable(group_test
    tools/tests/group_test.cpp
    engine/src/C4Group.cpp
    standard/src/Standard.cpp port/src/PortMath.cpp standard/src/StdFile.cpp standard/src/CStdFile.cpp
    standard/src/StdRegistry.cpp standard/src/StdConfig.cpp standard/src/StdResStr.cpp
    port/src/PlatformFile.cpp port/src/PlatformRegistry.cpp
    ${ZLIB_SOURCES})
  if(MINGW)
    target_link_options(group_test PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
  target_include_directories(group_test PRIVATE port/include port/generated standard/inc engine/inc engine/res)
  target_compile_definitions(group_test PRIVATE C4ENGINE)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(group_test PRIVATE -Wno-invalid-source-encoding -Wno-write-strings
      -Wno-writable-strings -Wno-deprecated-declarations)
  endif()
endif()
if(OPENPLANET_BUILD_TESTS)
  # Tests that need neither game data nor a display: ctest --test-dir build
  enable_testing()
  set(TEST_WARN_OPTS "")
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    set(TEST_WARN_OPTS -Wno-invalid-source-encoding -Wno-write-strings -Wno-writable-strings
      -Wno-deprecated-declarations)
  endif()

  add_executable(net_test tools/tests/net_test.cpp port/src/PlatformNet.cpp port/src/PlatformThread.cpp)
  target_include_directories(net_test PRIVATE port/include)
  target_compile_options(net_test PRIVATE ${TEST_WARN_OPTS})
  add_executable(input_test tools/tests/input_test.cpp port/src/PlatformInput.cpp
    standard/src/DInputX.cpp standard/src/StdJoystick.cpp)
  target_include_directories(input_test PRIVATE port/include standard/inc)
  target_link_libraries(input_test PRIVATE SDL3::SDL3)
  target_compile_options(input_test PRIVATE ${TEST_WARN_OPTS})
  add_executable(installer_test tools/tests/installer_test.cpp port/src/InstallerExtract.cpp ${ZLIB_SOURCES})
  target_include_directories(installer_test PRIVATE port/include)
  target_compile_options(installer_test PRIVATE ${TEST_WARN_OPTS})
  add_executable(download_test tools/tests/download_test.cpp port/src/InstallerDownload.cpp
    port/src/PlatformNet.cpp port/src/PlatformThread.cpp ${OPENPLANET_HTTPS_SOURCES})
  target_include_directories(download_test PRIVATE port/include)
  openplanet_link_https(download_test)
  target_compile_options(download_test PRIVATE ${TEST_WARN_OPTS})
  foreach(t net_test input_test group_test installer_test download_test)
    if(MINGW)
      target_link_options(${t} PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    if(WIN32 AND (t STREQUAL "net_test" OR t STREQUAL "download_test"))
      target_link_libraries(${t} PRIVATE ws2_32)
    endif()
  endforeach()
  if(WIN32)
    add_custom_command(TARGET input_test POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:input_test> $<TARGET_FILE_DIR:input_test>
      COMMAND_EXPAND_LISTS)
  endif()

  add_executable(compiler_test tools/tests/compiler_test.cpp engine/src/C4Compiler.cpp
    standard/src/Standard.cpp port/src/PortMath.cpp standard/src/StdFile.cpp
    port/src/PlatformFile.cpp port/src/PlatformRegistry.cpp standard/src/StdRegistry.cpp standard/src/StdConfig.cpp
    standard/src/StdResStr.cpp standard/src/CStdFile.cpp ${ZLIB_SOURCES})
  target_include_directories(compiler_test PRIVATE port/include port/generated standard/inc engine/inc engine/res)
  target_compile_definitions(compiler_test PRIVATE C4ENGINE)
  target_compile_options(compiler_test PRIVATE ${TEST_WARN_OPTS})
  if(MINGW)
    target_link_options(compiler_test PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
  add_test(NAME compiler_test COMMAND compiler_test)
  add_test(NAME net_test COMMAND net_test)
  add_test(NAME download_test COMMAND download_test)
  set_tests_properties(net_test PROPERTIES SKIP_RETURN_CODE 2) # no loopback binding (sandbox)
  add_test(NAME input_test COMMAND input_test)
  add_test(NAME group_test COMMAND group_test -)
  # With a downloaded freeware installer: cmake -DOPENPLANET_TEST_INSTALLER=cp465_free.exe
  set(OPENPLANET_TEST_INSTALLER "" CACHE FILEPATH "Freeware installer for installer_test (optional)")
  if(OPENPLANET_TEST_INSTALLER)
    add_test(NAME installer_test COMMAND installer_test ${OPENPLANET_TEST_INSTALLER}
             ${CMAKE_BINARY_DIR}/installer_test_out)
  endif()
  # With game data (cp465 install dir): cmake -DOPENPLANET_TEST_DATA=/path/to/ClonkPlanet
  set(OPENPLANET_TEST_DATA "" CACHE PATH "Game data directory for group_test (optional)")
  if(OPENPLANET_TEST_DATA)
    add_test(NAME group_test_data COMMAND group_test ${OPENPLANET_TEST_DATA})
  endif()
endif()
include(tools/tests/gfx_test.cmake OPTIONAL)

# Windows: put SDL3.dll next to the executables
if(WIN32)
  foreach(t openplanet)
    if(TARGET ${t})
      add_custom_command(TARGET ${t} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:${t}> $<TARGET_FILE_DIR:${t}>
        COMMAND_EXPAND_LISTS)
    endif()
  endforeach()
endif()

include(cmake/Packaging.cmake)
