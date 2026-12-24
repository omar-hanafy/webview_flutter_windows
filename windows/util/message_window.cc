#include "message_window.h"

#include <wil/win32_helpers.h>

namespace util {

wil::unique_hwnd CreateMessageWindow() {
  // Every Flutter engine in the process shares this window class. Registering
  // it right before use and never unregistering it means no engine can take it
  // away from another. Windows removes it when the process exits. Registering
  // it for this DLL instead of the executable keeps it separate from other
  // code that uses the same name.
  WNDCLASS window_class = {};
  window_class.lpszClassName = L"FlutterWebviewMessage";
  window_class.lpfnWndProc = &DefWindowProc;
  window_class.hInstance = wil::GetModuleInstanceHandle();
  if (!RegisterClass(&window_class) &&
      GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
    return nullptr;
  }
  return wil::unique_hwnd(
      CreateWindowEx(0, window_class.lpszClassName, L"", 0, 0, 0, 0, 0,
                     HWND_MESSAGE, nullptr, window_class.hInstance, nullptr));
}

}  // namespace util
