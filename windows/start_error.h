#pragma once

#include <windows.h>

#include <cstdint>
#include <expected>
#include <format>
#include <string>

// A step between WebviewController.initialize() and a webview that shows a
// page.
struct StartStep {
  // PlatformException.code and details['step']. Both are documented.
  const char* code;
  const char* name;
  // Begins the message, which is for people and may change.
  const char* failure;
};

// In the order they run.
namespace start_step {
inline constexpr StartStep kWindowsRuntime{
    "unsupported_platform", "windowsRuntime",
    "Initializing the Windows Runtime failed"};
inline constexpr StartStep kGraphicsCapture{
    "unsupported_platform", "graphicsCapture",
    "Windows::Graphics::Capture::GraphicsCaptureSession is not supported"};
inline constexpr StartStep kDirect3D11{
    "unsupported_platform", "direct3d11",
    "Creating the Direct3D 11 device failed"};
inline constexpr StartStep kDispatcherQueue{
    "unsupported_platform", "dispatcherQueue",
    "Initializing the UI thread dispatcher queue failed"};
inline constexpr StartStep kCompositor{"unsupported_platform", "compositor",
                                       "Creating the compositor failed"};
inline constexpr StartStep kEnvironment{
    "environment_creation_failed", "environment",
    "Creating the WebView2 environment failed"};
inline constexpr StartStep kMessageWindow{"webview_creation_failed",
                                          "messageWindow",
                                          "Creating the message window failed"};
inline constexpr StartStep kController{
    "webview_creation_failed", "controller",
    "Creating the WebView2 controller failed"};
inline constexpr StartStep kSurface{
    "webview_creation_failed", "surface",
    "Connecting the webview to its surface failed"};
inline constexpr StartStep kCapture{"webview_creation_failed", "capture",
                                    "Capturing the webview failed"};
}  // namespace start_step

// Why a webview did not start.
struct StartError {
  StartStep step;
  // The function that failed.
  const char* call;
  // S_OK if the call worked and only said that the feature is missing.
  HRESULT hr;

  std::string message() const {
    return SUCCEEDED(hr)
               ? std::format("{} ({} returned false).", step.failure, call)
               : std::format("{} ({}: HRESULT 0x{:08X}).", step.failure, call,
                             static_cast<uint32_t>(hr));
  }
};

// A step hands out what it created or the reason why it could not. There is no
// third state, so a caller cannot use a half-built object or lose the reason.
template <typename T>
using StartResult = std::expected<T, StartError>;

inline std::unexpected<StartError> StartFailure(const StartStep& step,
                                                const char* call, HRESULT hr) {
  return std::unexpected(StartError{step, call, hr});
}

// GetLastError() as an HRESULT that is always a failure.
inline HRESULT LastErrorResult() {
  const DWORD error = GetLastError();
  return error == ERROR_SUCCESS ? E_FAIL : HRESULT_FROM_WIN32(error);
}
