#include "webview_host.h"

#include <wrl.h>

#include <future>

#include "util/string_converter.h"

using namespace Microsoft::WRL;

// static
StartResult<std::shared_ptr<WebviewHost>> WebviewHost::Create(
    std::shared_ptr<WebviewPlatform> platform,
    std::optional<std::wstring> user_data_directory,
    std::optional<std::wstring> browser_exe_path,
    std::optional<std::string> arguments) {
  auto compositor = platform->graphics_context()->CreateCompositor();
  if (!compositor) {
    return std::unexpected(compositor.error());
  }

  wil::com_ptr<CoreWebView2EnvironmentOptions> opts;
  if (arguments.has_value()) {
    opts = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    const std::wstring warguments = util::Utf16FromUtf8(arguments.value());
    opts->put_AdditionalBrowserArguments(warguments.c_str());
  }

  std::promise<HRESULT> result_promise;
  wil::com_ptr<ICoreWebView2Environment> env;
  auto result = CreateCoreWebView2EnvironmentWithOptions(
      browser_exe_path.has_value() ? browser_exe_path->c_str() : nullptr,
      user_data_directory.has_value() ? user_data_directory->c_str() : nullptr,
      opts.get(),
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [&promise = result_promise, &ptr = env](
              HRESULT r, ICoreWebView2Environment* env) -> HRESULT {
            // The in-parameter is only borrowed for the duration of this
            // call, so take a real reference (AddRef) and publish it before
            // unblocking the waiting thread below.
            ptr = env;
            promise.set_value(r);
            return S_OK;
          })
          .Get());

  wil::com_ptr<ICoreWebView2Environment3> webview_env3;
  if (SUCCEEDED(result)) {
    // Blocks the calling thread until environment creation settles. This is
    // a one-time, fast operation and has been the field-proven behavior of
    // this plugin; the completion handler does not depend on this thread's
    // message pump being drained.
    result = result_promise.get_future().get();
    if (SUCCEEDED(result)) {
      webview_env3 = env.try_query<ICoreWebView2Environment3>();
      if (!webview_env3) {
        result = E_NOINTERFACE;
      }
    }
  }
  if (FAILED(result)) {
    return StartFailure(start_step::kEnvironment,
                        "CreateCoreWebView2EnvironmentWithOptions", result);
  }

  return std::shared_ptr<WebviewHost>(new WebviewHost(
      std::move(platform), std::move(*compositor), std::move(webview_env3)));
}

WebviewHost::WebviewHost(
    std::shared_ptr<WebviewPlatform> platform,
    winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor> compositor,
    wil::com_ptr<ICoreWebView2Environment3> webview_env)
    : platform_(std::move(platform)),
      compositor_(std::move(compositor)),
      webview_env_(std::move(webview_env)) {}

void WebviewHost::CreateWebview(HWND hwnd, HWND flutter_view_hwnd,
                                bool offscreen_only, bool owns_window,
                                WebviewCreationCallback callback) {
  CreateWebViewCompositionController(
      hwnd, [=, weak_self = weak_from_this()](
                StartResult<wil::com_ptr<ICoreWebView2CompositionController>>
                    controller) {
        const auto self = weak_self.lock();
        if (self && controller) {
          callback(Webview::Create(std::move(*controller), self, hwnd,
                                   flutter_view_hwnd, owns_window,
                                   offscreen_only));
          return;
        }

        // No webview took over the window.
        if (controller) {
          if (auto base = controller->try_query<ICoreWebView2Controller>()) {
            base->Close();
          }
        }
        if (owns_window) {
          DestroyWindow(hwnd);
        }
        // Without the host, the engine closed during the creation, and the
        // plugin that waits for the callback is gone too.
        if (self) {
          callback(std::unexpected(controller.error()));
        }
      });
}

void WebviewHost::CreateWebViewPointerInfo(
    PointerInfoCreationCallback callback) {
  wil::com_ptr<ICoreWebView2PointerInfo> pointer;
  webview_env_->CreateCoreWebView2PointerInfo(pointer.put());
  callback(std::move(pointer));
}

void WebviewHost::CreateWebViewCompositionController(
    HWND hwnd, CompositionControllerCreationCallback callback) {
  const auto failed = [callback](HRESULT hr) {
    callback(StartFailure(start_step::kController,
                          "CreateCoreWebView2CompositionController", hr));
  };
  auto hr = webview_env_->CreateCoreWebView2CompositionController(
      hwnd,
      Callback<
          ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler>(
          [callback, failed](HRESULT hr, ICoreWebView2CompositionController*
                                             compositionController) -> HRESULT {
            if (FAILED(hr) || !compositionController) {
              failed(FAILED(hr) ? hr : E_POINTER);
            } else {
              callback(wil::com_ptr<ICoreWebView2CompositionController>(
                  compositionController));
            }
            return S_OK;
          })
          .Get());

  if (FAILED(hr)) {
    failed(hr);
  }
}
