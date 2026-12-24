#include "flutter_window.h"

#include <flutter/flutter_engine.h>
#include <flutter/method_channel.h>
#include <flutter/standard_method_codec.h>

#include <memory>
#include <optional>
#include <string>
#include <variant>

#include "flutter/generated_plugin_registrant.h"
#include "start_faults.h"

namespace {

// A window with its own engine, like those of a multi-window app.
class SecondWindow : public FlutterWindow {
 public:
  using FlutterWindow::FlutterWindow;

  // Completes |result| once the window and its engine are gone.
  void ReplyWhenClosed(std::unique_ptr<flutter::MethodResult<>> result) {
    result_ = std::move(result);
  }

 protected:
  void OnDestroy() override {
    FlutterWindow::OnDestroy();
    if (result_) {
      result_->Success();
      result_ = nullptr;
    }
  }

 private:
  std::unique_ptr<flutter::MethodResult<>> result_;
};

void OpenSecondWindow(flutter::DartProject project,
                      const std::string& dart_entrypoint,
                      std::unique_ptr<flutter::MethodResult<>> result) {
  static std::unique_ptr<SecondWindow> window;
  project.set_dart_entrypoint(dart_entrypoint);
  window = std::make_unique<SecondWindow>(project);
  if (window->Create(L"Second window", Win32Window::Point(100, 100),
                     Win32Window::Size(800, 600))) {
    window->ReplyWhenClosed(std::move(result));
  } else {
    result->Error("window_failed", "The second window did not open.");
  }
}

// Lets integration_test/multi_window_test.dart open a second window, and lets
// that window close itself. Also lets the tests make webviews fail to start.
void RegisterTestChannel(flutter::FlutterEngine* engine, HWND window,
                         const flutter::DartProject& project) {
  flutter::MethodChannel<> channel(
      engine->messenger(), "webview_flutter_windows_example/test",
      &flutter::StandardMethodCodec::GetInstance());
  channel.SetMethodCallHandler(
      [window, project](const flutter::MethodCall<>& call,
                        std::unique_ptr<flutter::MethodResult<>> result) {
        if (call.method_name() == "openSecondWindow") {
          OpenSecondWindow(project, std::get<std::string>(*call.arguments()),
                           std::move(result));
        } else if (call.method_name() == "closeWindow") {
          PostMessage(window, WM_CLOSE, 0, 0);
          result->Success();
        } else if (!HandleStartFault(call, *result)) {
          result->NotImplemented();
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
  RegisterTestChannel(flutter_controller_->engine(), GetHandle(), project_);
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
