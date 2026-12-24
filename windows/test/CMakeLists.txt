# Standalone native unit test project.
#
# This is intentionally NOT part of the plugin build (windows/CMakeLists.txt):
# consumers of the plugin must never compile or run these tests. CI (and
# developers on Windows) build it directly:
#
#   cmake -S windows/test -B build/native_tests
#   cmake --build build/native_tests --config Release
#   ctest --test-dir build/native_tests -C Release --output-on-failure
cmake_minimum_required(VERSION 3.20)

project(webview_windows_native_tests LANGUAGES CXX)

set(WIL_VERSION "1.0.260126.7")
set(WEBVIEW_VERSION "1.0.3967.48")

include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/nuget.cmake)

# Header-only usage: the tests need the WebView2/WIL headers (for webview.h),
# not the loader import library or MSBuild .targets wiring.
ensure_nuget_package(Microsoft.Windows.ImplementationLibrary ${WIL_VERSION}
                     build/native/Microsoft.Windows.ImplementationLibrary.targets
                     WIL_PACKAGE_DIR)
ensure_nuget_package(Microsoft.Web.WebView2 ${WEBVIEW_VERSION}
                     build/native/Microsoft.Web.WebView2.targets
                     WEBVIEW_PACKAGE_DIR)

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
  URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
# Match the dynamically linked runtime (/MD) used by the code under test.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(webview_windows_unittests
  string_converter_test.cc
  cursor_util_test.cc
  virtual_key_state_test.cc
  surface_geometry_test.cc
  message_window_test.cc
  texture_bridge_test.cc
  webview_platform_test.cc
  ../graphics_context.cc
  ../texture_bridge.cc
  ../webview_platform.cc
  ../util/string_converter.cc
  ../util/cursor_util.cc
  ../util/direct3d11.interop.cc
  ../util/message_window.cc
  ../util/rohelper.cc
)

# webview_platform_test.cc decides which functions these files find.
set_source_files_properties(../util/direct3d11.interop.cc ../util/rohelper.cc
  PROPERTIES COMPILE_DEFINITIONS GetProcAddress=TestGetProcAddress
)

target_compile_features(webview_windows_unittests PRIVATE cxx_std_23)
# Mirror the defines the plugin itself builds with (Flutter's
# apply_standard_settings). Deliberately no WIN32_LEAN_AND_MEAN: the
# MIDL-generated WebView2.h needs the COM base headers from <windows.h>.
target_compile_definitions(webview_windows_unittests PRIVATE
  UNICODE _UNICODE NOMINMAX
)

target_include_directories(webview_windows_unittests PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/..
  "${WEBVIEW_PACKAGE_DIR}/build/native/include"
  "${WIL_PACKAGE_DIR}/include"
)

target_link_libraries(webview_windows_unittests PRIVATE
  GTest::gtest_main coremessaging runtimeobject
)
# TestGetProcAddress inherits the dllimport of the function it stands in for.
target_link_options(webview_windows_unittests PRIVATE /IGNORE:4217,4286)

include(GoogleTest)
enable_testing()
gtest_discover_tests(webview_windows_unittests DISCOVERY_TIMEOUT 60)

# Which plugin a registrant reaches next to webview_windows.
add_subdirectory(registration)
