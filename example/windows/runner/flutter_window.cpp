#include "flutter_window.h"

#include <flutter/flutter_engine.h>
#include <flutter/method_channel.h>
#include <flutter/standard_method_codec.h>
#include <webview_flutter_windows/webview_windows_plugin.h>

#include <memory>
#include <optional>

#include "flutter/generated_plugin_registrant.h"

namespace {

// Opens and closes a second engine that loads the plugin, as a multi-window
// app does when one of its windows closes.
bool OpenAndCloseSecondEngine(const flutter::DartProject& project) {
  flutter::FlutterEngine engine(project);
  if (!engine.Run()) {
    return false;
  }
  WebviewWindowsPluginRegisterWithRegistrar(
      engine.GetRegistrarForPlugin("WebviewWindowsPlugin"));
  return true;
}

// Lets integration_test/controller_lifecycle_test.dart do that while the app
// is running.
void RegisterTestChannel(flutter::FlutterEngine* engine,
                         const flutter::DartProject& project) {
  flutter::MethodChannel<> channel(
      engine->messenger(), "webview_flutter_windows_example/test",
      &flutter::StandardMethodCodec::GetInstance());
  channel.SetMethodCallHandler(
      [project](const flutter::MethodCall<>& call,
                std::unique_ptr<flutter::MethodResult<>> result) {
        if (call.method_name() != "openAndCloseSecondEngine") {
          result->NotImplemented();
        } else if (OpenAndCloseSecondEngine(project)) {
          result->Success();
        } else {
          result->Error("engine_failed", "The second engine did not start.");
        }
      });
}

}  // namespace

FlutterWindow::FlutterWindow(const flutter::DartProject& project)
    : project_(project) {}

FlutterWindow::~FlutterWindow() {}

bool FlutterWindow::OnCreate() {
  if (!Win32Window::OnCreate()) {
    return false;
  }

  RECT frame = GetClientArea();

  // The size here must match the window dimensions to avoid unnecessary surface
  // creation / destruction in the startup path.
  flutter_controller_ = std::make_unique<flutter::FlutterViewController>(
      frame.right - frame.left, frame.bottom - frame.top, project_);
  // Ensure that basic setup of the controller was successful.
  if (!flutter_controller_->engine() || !flutter_controller_->view()) {
    return false;
  }
  RegisterPlugins(flutter_controller_->engine());
  RegisterTestChannel(flutter_controller_->engine(), project_);
  SetChildContent(flutter_controller_->view()->GetNativeWindow());

  flutter_controller_->engine()->SetNextFrameCallback([&]() {
    this->Show();
  });

  // Flutter can complete the first frame before the "show window" callback is
  // registered. The following call ensures a frame is pending to ensure the
  // window is shown. It is a no-op if the first frame hasn't completed yet.
  flutter_controller_->ForceRedraw();

  return true;
}

void FlutterWindow::OnDestroy() {
  if (flutter_controller_) {
    flutter_controller_ = nullptr;
  }

  Win32Window::OnDestroy();
}

LRESULT
FlutterWindow::MessageHandler(HWND hwnd, UINT const message,
                              WPARAM const wparam,
                              LPARAM const lparam) noexcept {
  // Give Flutter, including plugins, an opportunity to handle window messages.
  if (flutter_controller_) {
    std::optional<LRESULT> result =
        flutter_controller_->HandleTopLevelWindowProc(hwnd, message, wparam,
                                                      lparam);
    if (result) {
      return *result;
    }
  }

  switch (message) {
    case WM_FONTCHANGE:
      flutter_controller_->engine()->ReloadSystemFonts();
      break;
  }

  return Win32Window::MessageHandler(hwnd, message, wparam, lparam);
}
