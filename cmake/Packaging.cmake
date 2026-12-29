# OpenPlanet Engine - app bundle (macOS), Windows resources, install rules, CPack
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
# Included at the end of the top-level CMakeLists.txt.
#
#   macOS    build/OpenPlanet.app (SDL3 in Contents/Frameworks, ad-hoc signed); cpack -> DMG
#   Windows  openplanet.exe as GUI program with icon + version resource; cpack -> ZIP
#   Linux    cmake --install (bin, .desktop, icons, docs); cpack -> TGZ

set(OP_RES ${CMAKE_SOURCE_DIR}/port/res)
set(OP_ID org.openplanet.engine)
set(OP_COPYRIGHT "Copyright (c) 2026 OpenPlanet Engine contributors. ISC License. Engine (c) Matthes Bender, RedWolf Design.")
option(OPENPLANET_BUNDLE_SDL "Linux: install libSDL3 next to the program (relocatable package)" OFF)

# ------------------------------------------------------------------ macOS ---
if(APPLE AND NOT IOS)
  if(CMAKE_OSX_DEPLOYMENT_TARGET)
    set(OPENPLANET_MACOS_MIN ${CMAKE_OSX_DEPLOYMENT_TARGET})
  else()
    set(OPENPLANET_MACOS_MIN 11.0)
  endif()
  target_sources(openplanet PRIVATE ${OP_RES}/OpenPlanet.icns)
  set_source_files_properties(${OP_RES}/OpenPlanet.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(openplanet PROPERTIES
    MACOSX_BUNDLE ON
    OUTPUT_NAME OpenPlanet
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/cmake/Info.plist.in
    MACOSX_BUNDLE_EXECUTABLE_NAME OpenPlanet
    MACOSX_BUNDLE_BUNDLE_NAME "OpenPlanet Engine"
    MACOSX_BUNDLE_GUI_IDENTIFIER ${OP_ID}
    MACOSX_BUNDLE_ICON_FILE OpenPlanet.icns
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_COPYRIGHT "${OP_COPYRIGHT}")
  add_custom_command(TARGET openplanet POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_BUNDLE_DIR:openplanet> -DEXE=$<TARGET_FILE:openplanet>
            -P ${CMAKE_SOURCE_DIR}/cmake/MacBundleFixup.cmake
    COMMENT "Bundling SDL3 into OpenPlanet.app and signing")
  # Convenience for development and scripts: build/openplanet -> binary inside the bundle
  add_custom_command(TARGET openplanet POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E create_symlink OpenPlanet.app/Contents/MacOS/OpenPlanet
            ${CMAKE_BINARY_DIR}/openplanet
    VERBATIM)
  install(DIRECTORY $<TARGET_BUNDLE_DIR:openplanet> DESTINATION . USE_SOURCE_PERMISSIONS)
  install(FILES ${CMAKE_SOURCE_DIR}/LICENSE DESTINATION .)
  install(FILES ${CMAKE_SOURCE_DIR}/engine/license.txt RENAME RedWolf-license.txt DESTINATION .)
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/LICENSES DESTINATION .)
  set(CPACK_GENERATOR DragNDrop)
  set(CPACK_DMG_VOLUME_NAME "OpenPlanet Engine")
  set(CPACK_DMG_FORMAT UDZO)
  string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _op_arch)
  set(OP_PLATFORM macos-${_op_arch})
endif()

# ---------------------------------------------------------------- Windows ---
if(WIN32)
  set(OPENPLANET_ICO ${OP_RES}/OpenPlanet.ico)
  configure_file(${OP_RES}/openplanet.rc.in ${CMAKE_BINARY_DIR}/openplanet.rc @ONLY)
  # GUI subsystem: no console window. The log goes to Clonk4.log in the config folder.
  set_target_properties(openplanet PROPERTIES WIN32_EXECUTABLE ON)
  target_sources(openplanet PRIVATE ${CMAKE_BINARY_DIR}/openplanet.rc)
  install(TARGETS openplanet RUNTIME DESTINATION .)
  install(FILES $<TARGET_RUNTIME_DLLS:openplanet> DESTINATION . OPTIONAL)
  install(FILES ${CMAKE_SOURCE_DIR}/LICENSE DESTINATION .)
  install(FILES ${CMAKE_SOURCE_DIR}/engine/license.txt RENAME RedWolf-license.txt DESTINATION .)
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/LICENSES DESTINATION .)
  set(CPACK_GENERATOR ZIP)
  set(OP_PLATFORM windows-x86_64)
endif()

# ------------------------------------------------------------------ Linux ---
if(UNIX AND NOT APPLE AND NOT ANDROID)
  include(GNUInstallDirs)
  if(OPENPLANET_BUNDLE_SDL)
    set_target_properties(openplanet PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
    # SDL3::SDL3 is an alias in some installs (install() does not take aliases)
    get_target_property(OP_SDL_TARGET SDL3::SDL3 ALIASED_TARGET)
    if(NOT OP_SDL_TARGET)
      set(OP_SDL_TARGET SDL3::SDL3)
    endif()
    install(IMPORTED_RUNTIME_ARTIFACTS ${OP_SDL_TARGET} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
  endif()
  install(TARGETS openplanet RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES ${OP_RES}/org.openplanet.engine.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES ${OP_RES}/openplanet.png
          DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
  install(FILES ${OP_RES}/openplanet-512.png RENAME openplanet.png
          DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps)
  install(FILES ${CMAKE_SOURCE_DIR}/LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/openplanet)
  install(FILES ${CMAKE_SOURCE_DIR}/engine/license.txt RENAME RedWolf-license.txt
          DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/openplanet)
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/LICENSES DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/openplanet)
  set(CPACK_GENERATOR TGZ)
  set(OP_PLATFORM linux-${CMAKE_SYSTEM_PROCESSOR})
endif()

# ------------------------------------------------------------------ CPack ---
if(OP_PLATFORM)
  set(CPACK_PACKAGE_NAME openplanet)
  set(CPACK_PACKAGE_VENDOR "OpenPlanet Engine contributors")
  set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "OpenPlanet Engine - port of the Clonk Planet engine")
  set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_SOURCE_DIR}/LICENSE)
  set(CPACK_PACKAGE_FILE_NAME openplanet-${PROJECT_VERSION}-${OP_PLATFORM})
  set(CPACK_PACKAGE_CHECKSUM SHA256)
  include(CPack)
endif()
