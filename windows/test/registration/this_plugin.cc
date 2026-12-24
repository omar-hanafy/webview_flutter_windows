#define FLUTTER_PLUGIN_IMPL
#include <webview_flutter_windows/webview_flutter_windows_plugin.h>

void WebviewFlutterWindowsPluginRegisterWithRegistrar(
    FlutterDesktopPluginRegistrarRef registrar) {
  registrar->plugin = "webview_flutter_windows";
}
