#pragma once

#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <wil/com.h>

#include <functional>
#include <memory>

#include "graphics_context.h"
#include "webview.h"
#include "webview_platform.h"
#include "windows.ui.composition.h"

// The compositor and the browser environment of one engine. It exists as long
// as a webview does, and the next one after that starts with a new host.
class WebviewHost : public std::enable_shared_from_this<WebviewHost> {
 public:
  typedef std::function<void(StartResult<std::unique_ptr<Webview>>)>
      WebviewCreationCallback;
  // Called with nothing if WebView2 cannot create the pointer info.
  typedef std::function<void(wil::com_ptr<ICoreWebView2PointerInfo>)>
      PointerInfoCreationCallback;

  [[nodiscard]] static StartResult<std::shared_ptr<WebviewHost>> Create(
      std::shared_ptr<WebviewPlatform> platform,
      std::optional<std::wstring> user_data_directory = std::nullopt,
      std::optional<std::wstring> browser_exe_path = std::nullopt,
      std::optional<std::string> arguments = std::nullopt);

  // Calls |callback| with the webview or an error. If the host is destroyed
  // first, the creation is abandoned and |callback| is never called.
  void CreateWebview(HWND hwnd, HWND flutter_view_hwnd, bool offscreen_only,
                     bool owns_window, WebviewCreationCallback callback);

  void CreateWebViewPointerInfo(PointerInfoCreationCallback cb);

  GraphicsContext* graphics_context() const {
    return platform_->graphics_context();
  }
  const winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor>& compositor()
      const {
    return compositor_;
  }

 private:
  typedef std::function<void(
      StartResult<wil::com_ptr<ICoreWebView2CompositionController>>)>
      CompositionControllerCreationCallback;

  // Declared first, so that everything made with it goes before it does.
  std::shared_ptr<WebviewPlatform> platform_;
  winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor> compositor_;
  wil::com_ptr<ICoreWebView2Environment3> webview_env_;

  WebviewHost(
      std::shared_ptr<WebviewPlatform> platform,
      winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor> compositor,
      wil::com_ptr<ICoreWebView2Environment3> webview_env);
  void CreateWebViewCompositionController(
      HWND hwnd, CompositionControllerCreationCallback cb);
};
