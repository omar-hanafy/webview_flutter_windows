# Shared NuGet tooling for the plugin build and the native test build.
#
# Provides:
#   NUGET                       - path to a nuget executable (found or downloaded)
#   ensure_nuget_package(...)   - configure-time package install
#
# The NuGet packages are installed at configure time so imported .targets
# files (referenced by target_link_libraries) already exist when the build
# system is generated. A build-time download is too late: MSBuild evaluates
# those imports while loading the project, before any custom build step runs.

set(NUGET_VERSION 7.6.0)
set(NUGET_SHA256 751ee5e79481626a428c1241dc7f94bca2739b32588e669715bc5fb54d8fb8a2)

# Find or download NuGet. The download stays in this plugin's own build folder,
# because other plugins keep another version in the top-level one and stop when
# they find ours there.
find_program(NUGET nuget)
if(NOT NUGET)
  set(NUGET "${CMAKE_CURRENT_BINARY_DIR}/nuget-${NUGET_VERSION}.exe")
  message(NOTICE "Nuget is not installed. Using ${NUGET}.")

  # Versions up to 1.3.3 left nuget 7.6.0 in the top-level folder. Removing it
  # once lets an app upgrade without "flutter clean". Where this plugin was never
  # built before, the file belongs to another plugin.
  set(_old_nuget "${CMAKE_BINARY_DIR}/nuget.exe")
  if(EXISTS "${_old_nuget}" AND NOT EXISTS "${NUGET}"
     AND EXISTS "${CMAKE_CURRENT_BINARY_DIR}/cmake_install.cmake")
    file(SHA256 "${_old_nuget}" _old_nuget_hash)
    if(_old_nuget_hash STREQUAL "751ee5e79481626a428c1241dc7f94bca2739b32588e669715bc5fb54d8fb8a2")
      file(REMOVE "${_old_nuget}")
    endif()
  endif()

  # Skips the download when the file is there and replaces a damaged one.
  file(DOWNLOAD "https://dist.nuget.org/win-x86-commandline/v${NUGET_VERSION}/nuget.exe" "${NUGET}"
       EXPECTED_HASH SHA256=${NUGET_SHA256}
       TLS_VERIFY ON)
endif()

# Return the installed package root in OUT_DIR. Sibling Flutter plugins can
# use their own versions of these packages in the top-level build directory.
function(ensure_nuget_package PACKAGE_ID PACKAGE_VERSION SENTINEL_FILE OUT_DIR)
  set(_packages_dir "${CMAKE_CURRENT_BINARY_DIR}/packages")
  set(_package_dir "${_packages_dir}/${PACKAGE_ID}.${PACKAGE_VERSION}")
  set(_sentinel_path "${_package_dir}/${SENTINEL_FILE}")
  if(NOT EXISTS "${_sentinel_path}")
    message(STATUS "Installing NuGet package ${PACKAGE_ID} ${PACKAGE_VERSION}")
    execute_process(
      COMMAND "${NUGET}" install "${PACKAGE_ID}" -Version "${PACKAGE_VERSION}"
              -OutputDirectory "${_packages_dir}" -NonInteractive
      RESULT_VARIABLE _nuget_result)
    if(NOT _nuget_result STREQUAL "0")
      message(FATAL_ERROR
              "NuGet install failed for ${PACKAGE_ID} (exit code ${_nuget_result})")
    endif()
    if(NOT EXISTS "${_sentinel_path}")
      message(FATAL_ERROR "NuGet did not install the required file: ${_sentinel_path}")
    endif()
  endif()
  set(${OUT_DIR} "${_package_dir}" PARENT_SCOPE)
endfunction()
