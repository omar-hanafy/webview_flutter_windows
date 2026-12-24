// Must not compile. Both headers give the same name to different plugins, and
// without an error one of them would take the calls meant for the other.
#ifdef WEBVIEW_WINDOWS_FIRST
#include <webview_windows/webview_windows_plugin.h>
#include <webview_flutter_windows/webview_windows_plugin.h>
#else
#include <webview_flutter_windows/webview_windows_plugin.h>
#include <webview_windows/webview_windows_plugin.h>
#endif
