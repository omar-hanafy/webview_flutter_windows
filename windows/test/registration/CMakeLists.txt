# Checks which plugin a registrant reaches in an app that also contains
# webview_windows. The headers are the real ones, and two small libraries stand
# in for the plugins.

# What a Flutter runner compiles its registrant with.
set(CMAKE_CXX_STANDARD 17)
add_compile_options(/W4 /WX /wd4100)
include_directories(. ../../include)

add_library(this_plugin SHARED this_plugin.cc)
add_library(webview_windows_plugin SHARED webview_windows_plugin.cc)

add_executable(registration_unittests
  generated_registrant_test.cc
  old_header_test.cc
)
target_link_libraries(registration_unittests PRIVATE
  this_plugin webview_windows_plugin GTest::gtest_main
)
gtest_discover_tests(registration_unittests DISCOVERY_TIMEOUT 60)

# A file with both old headers must not compile, whichever comes first.
add_library(webview_windows_header_first OBJECT EXCLUDE_FROM_ALL both_old_headers.cc)
target_compile_definitions(webview_windows_header_first PRIVATE WEBVIEW_WINDOWS_FIRST)
add_library(webview_windows_header_last OBJECT EXCLUDE_FROM_ALL both_old_headers.cc)

foreach(order first last)
  add_test(NAME RegistrationTest.BothOldHeadersDoNotCompile_webview_windows_${order}
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config $<CONFIG>
            --target webview_windows_header_${order}
  )
endforeach()
set_tests_properties(RegistrationTest.BothOldHeadersDoNotCompile_webview_windows_first
  PROPERTIES PASS_REGULAR_EXPRESSION "webview_windows uses the same name")
set_tests_properties(RegistrationTest.BothOldHeadersDoNotCompile_webview_windows_last
  PROPERTIES PASS_REGULAR_EXPRESSION "error C2883")
