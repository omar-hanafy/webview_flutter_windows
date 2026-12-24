#ifndef FLUTTER_PLUGIN_WEBVIEW_FLUTTER_WINDOWS_OLD_HEADER_H_
#define FLUTTER_PLUGIN_WEBVIEW_FLUTTER_WINDOWS_OLD_HEADER_H_

// Keeps code that registers this plugin by hand building under its old name.
// New code uses webview_flutter_windows_plugin.h.
//
// The old name also belongs to webview_windows, so this file must never declare
// or export it with C linkage: the linker would then connect both plugins to
// one library.

#ifdef FLUTTER_PLUGIN_WEBVIEW_WINDOWS_PLUGIN_H_
#error "webview_windows uses the same name. Include <webview_flutter_windows/webview_flutter_windows_plugin.h> and call WebviewFlutterWindowsPluginRegisterWithRegistrar."
#endif

#include "webview_flutter_windows_plugin.h"

namespace webview_flutter_windows {

inline void WebviewWindowsPluginRegisterWithRegistrar(
    FlutterDesktopPluginRegistrarRef registrar) {
  WebviewFlutterWindowsPluginRegisterWithRegistrar(registrar);
}

}  // namespace webview_flutter_windows

using webview_flutter_windows::WebviewWindowsPluginRegisterWithRegistrar;

#endif  // FLUTTER_PLUGIN_WEBVIEW_FLUTTER_WINDOWS_OLD_HEADER_H_
