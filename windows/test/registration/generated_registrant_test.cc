#include <gtest/gtest.h>

// What Flutter generates for an app with both plugins.
#include <webview_flutter_windows/webview_flutter_windows_plugin.h>
#include <webview_windows/webview_windows_plugin.h>

TEST(RegistrationTest, EachFunctionReachesItsOwnPlugin) {
  FlutterDesktopPluginRegistrar registrar{};
  WebviewFlutterWindowsPluginRegisterWithRegistrar(&registrar);
  EXPECT_STREQ(registrar.plugin, "webview_flutter_windows");
  WebviewWindowsPluginRegisterWithRegistrar(&registrar);
  EXPECT_STREQ(registrar.plugin, "webview_windows");
}
