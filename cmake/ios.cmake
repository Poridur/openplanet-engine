# OpenPlanet Engine - iOS / iPadOS build (included from CMakeLists.txt if IOS)
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
#
# Simulator (arm64), see docs/IOS.md:
#   cmake -S . -B build-ios-sim -G Ninja -DCMAKE_SYSTEM_NAME=iOS \
#         -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES=arm64 \
#         -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DOPENPLANET_SDL3_SOURCE=/path/to/SDL3-3.4.x
#   ninja -C build-ios-sim openplanet        -> build-ios-sim/openplanet.app
# Device: same with -DCMAKE_OSX_SYSROOT=iphoneos and a signing identity
# (OPENPLANET_IOS_SIGN_IDENTITY), or the Xcode generator (-G Xcode).
#
# Part 1 (this file, before find_package(SDL3)): SDL3 is built from its source
# tree as a static library. Part 2: openplanet_ios_bundle(<target>) turns the
# executable into an app bundle.

set(OPENPLANET_SDL3_SOURCE "" CACHE PATH "SDL3 source tree (release tarball) built as part of the iOS app")
set(OPENPLANET_IOS_BUNDLE_ID "org.openplanet.engine" CACHE STRING "CFBundleIdentifier of the iOS app")
set(OPENPLANET_IOS_SIGN_IDENTITY "-" CACHE STRING "codesign identity for the app bundle (- = ad hoc, enough for the simulator)")
set(OPENPLANET_IOS_ENTITLEMENTS "" CACHE FILEPATH "Entitlements plist for device builds (optional)")
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum iOS version" FORCE)
endif()
# tools/tests are desktop programs
set(OPENPLANET_BUILD_TESTS OFF CACHE BOOL "Build tools/tests" FORCE)

if(OPENPLANET_SDL3_SOURCE)
  if(NOT EXISTS "${OPENPLANET_SDL3_SOURCE}/CMakeLists.txt")
    message(FATAL_ERROR "OPENPLANET_SDL3_SOURCE=${OPENPLANET_SDL3_SOURCE} is not an SDL3 source tree")
  endif()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  add_subdirectory("${OPENPLANET_SDL3_SOURCE}" "${CMAKE_BINARY_DIR}/SDL3" EXCLUDE_FROM_ALL)
endif()
# else: find_package(SDL3) must find an SDL3 built for iOS (CMAKE_PREFIX_PATH / SDL3_DIR)

if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
  set(OPENPLANET_IOS_PLATFORM "iPhoneSimulator")
else()
  set(OPENPLANET_IOS_PLATFORM "iPhoneOS")
endif()

function(openplanet_ios_bundle target)
  set_target_properties(${target} PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/port/ios/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${OPENPLANET_IOS_BUNDLE_ID}"
    MACOSX_BUNDLE_BUNDLE_NAME "OpenPlanet"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${OPENPLANET_IOS_BUNDLE_ID}"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}")
  # SDL3 needs these system frameworks when it is linked statically
  target_link_libraries(${target} PRIVATE
    "-framework AVFoundation" "-framework AudioToolbox" "-framework CoreAudio"
    "-framework CoreBluetooth" "-framework CoreGraphics" "-framework CoreHaptics"
    "-framework CoreMotion" "-framework Foundation" "-framework GameController"
    "-framework Metal" "-framework OpenGLES" "-framework QuartzCore" "-framework UIKit"
    "-framework UniformTypeIdentifiers")
  # app icon + launch screen colour/logo (port/ios/Assets.xcassets, regenerate with
  # "python3 tools/make_icon.py --ios"). Xcode compiles the catalog itself; with Ninja/Makefiles
  # actool does it before the bundle is signed.
  set(_assets "${CMAKE_SOURCE_DIR}/port/ios/Assets.xcassets")
  if(CMAKE_GENERATOR STREQUAL "Xcode")
    target_sources(${target} PRIVATE "${_assets}")
    set_source_files_properties("${_assets}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(${target} PROPERTIES
      XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
  else()
    if(OPENPLANET_IOS_PLATFORM STREQUAL "iPhoneSimulator")
      set(_actool_platform iphonesimulator)
    else()
      set(_actool_platform iphoneos)
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND xcrun actool --output-format human-readable-text --notices --warnings
              --platform ${_actool_platform} --minimum-deployment-target ${CMAKE_OSX_DEPLOYMENT_TARGET}
              --target-device iphone --target-device ipad --app-icon AppIcon
              --output-partial-info-plist "${CMAKE_BINARY_DIR}/assetcatalog_info.plist"
              --compile "$<TARGET_BUNDLE_DIR:${target}>" "${_assets}"
      COMMENT "Compiling the asset catalog (app icon, launch screen)"
      VERBATIM)
  endif()
  # Ninja/Makefiles: sign the bundle (Xcode does it itself)
  if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
    set(_ent "")
    if(OPENPLANET_IOS_ENTITLEMENTS)
      set(_ent --entitlements "${OPENPLANET_IOS_ENTITLEMENTS}")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND codesign --force --sign "${OPENPLANET_IOS_SIGN_IDENTITY}" --timestamp=none ${_ent}
              "$<TARGET_BUNDLE_DIR:${target}>"
      COMMENT "Signing $<TARGET_BUNDLE_DIR_NAME:${target}> (${OPENPLANET_IOS_SIGN_IDENTITY})"
      VERBATIM)
  endif()
endfunction()
