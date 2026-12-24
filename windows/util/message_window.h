#pragma once

#include <windows.h>

#include <wil/resource.h>

namespace util {

// Creates a hidden message-only window. Returns an empty handle on failure,
// with the reason in GetLastError().
wil::unique_hwnd CreateMessageWindow();

}  // namespace util
