#define FLUTTER_PLUGIN_IMPL
#include <webview_windows/webview_windows_plugin.h>

void WebviewWindowsPluginRegisterWithRegistrar(
    FlutterDesktopPluginRegistrarRef registrar) {
  registrar->plugin = "webview_windows";
}
