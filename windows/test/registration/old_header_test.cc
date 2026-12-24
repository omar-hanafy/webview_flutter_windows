#include <gtest/gtest.h>

// A registrant that was written by hand for version 1.3.3 or older.
#include <webview_flutter_windows/webview_windows_plugin.h>

TEST(RegistrationTest, OldNameReachesThisPlugin) {
  FlutterDesktopPluginRegistrar registrar{};
  WebviewWindowsPluginRegisterWithRegistrar(&registrar);
  EXPECT_STREQ(registrar.plugin, "webview_flutter_windows");
}

TEST(RegistrationTest, OldNameWorksQualifiedAndAsAPointer) {
  void (*registration)(FlutterDesktopPluginRegistrarRef) =
      ::WebviewWindowsPluginRegisterWithRegistrar;
  FlutterDesktopPluginRegistrar registrar{};
  registration(&registrar);
  EXPECT_STREQ(registrar.plugin, "webview_flutter_windows");
}
