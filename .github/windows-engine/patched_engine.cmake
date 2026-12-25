# Makes a Flutter Windows app ship flutter_windows.dll from this fork's release.
#
# Copy this file to the app's windows/ folder. In windows/CMakeLists.txt, directly after
# add_subdirectory(${FLUTTER_MANAGED_DIR}), add:
#
#   include(patched_engine.cmake)
#   use_patched_flutter_engine(
#     ENGINE  <content of bin/internal/engine.version in the Flutter SDK>
#     URL     https://github.com/MikeChongCan/flutter/releases/download/<tag>
#     DEBUG   <SHA-256 of flutter_windows.debug.dll>
#     PROFILE <SHA-256 of flutter_windows.profile.dll>
#     RELEASE <SHA-256 of flutter_windows.dll>)
#
# The exports are the same as in the official DLL, so the app still links to the official
# import library. Nothing in the Flutter SDK changes.
function(use_patched_flutter_engine)
  cmake_parse_arguments(PARSE_ARGV 0 ARG "" "ENGINE;URL;DEBUG;PROFILE;RELEASE" "")
  foreach(name ENGINE URL DEBUG PROFILE RELEASE)
    if(NOT ARG_${name})
      message(FATAL_ERROR "use_patched_flutter_engine: ${name} is missing")
    endif()
  endforeach()
  # Flutter's own CMake file sets the default platform, and only in its own folder.
  get_directory_property(platform DIRECTORY "${FLUTTER_MANAGED_DIR}" DEFINITION FLUTTER_TARGET_PLATFORM)
  if(NOT platform STREQUAL "windows-x64")
    message(FATAL_ERROR "The patched Flutter engine is only built for windows-x64, not ${platform}.")
  endif()

  # The DLL must come from the same engine as the SDK's Dart compiler.
  get_directory_property(sdk DIRECTORY "${FLUTTER_MANAGED_DIR}" DEFINITION FLUTTER_ROOT)
  file(STRINGS "${sdk}/bin/cache/engine.stamp" engine LIMIT_COUNT 1)
  # Check again when the SDK changes, also in a build started from Visual Studio.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${sdk}/bin/cache/engine.stamp")
  if(NOT engine STREQUAL ARG_ENGINE)
    message(FATAL_ERROR
      "The patched Flutter engine is for engine ${ARG_ENGINE}, but this Flutter SDK has ${engine}. "
      "After a Flutter upgrade, remove use_patched_flutter_engine() or pin a new release.")
  endif()

  set(dir "${CMAKE_BINARY_DIR}/patched_engine")
  foreach(config Debug Profile Release)
    string(TOUPPER "${config}" key)
    string(TOLOWER ".${config}" suffix)
    if(config STREQUAL "Release")
      set(suffix "")
    endif()
    # Skips the download if the file is there with the right hash. Stops if the hash is wrong.
    file(DOWNLOAD "${ARG_URL}/flutter_windows${suffix}.dll" "${dir}/${config}/flutter_windows.dll"
      EXPECTED_HASH "SHA256=${ARG_${key}}" TLS_VERIFY ON)
  endforeach()
  # The app template installs this file next to the executable.
  set(FLUTTER_LIBRARY "${dir}/$<CONFIG>/flutter_windows.dll" PARENT_SCOPE)
endfunction()
