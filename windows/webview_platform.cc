#include "webview_platform.h"

#include <DispatcherQueue.h>
#include <shlobj.h>
#include <windows.graphics.capture.h>
#include <windows.system.h>

#include <filesystem>

// static
StartResult<std::shared_ptr<WebviewPlatform>> WebviewPlatform::Create() {
  std::shared_ptr<WebviewPlatform> platform(new WebviewPlatform());
  // The queue comes last, so that no other failure ever leaves one behind.
  using Step = StartResult<void> (WebviewPlatform::*)();
  for (const Step step : {&WebviewPlatform::InitializeWindowsRuntime,
                          &WebviewPlatform::CheckGraphicsCapture,
                          &WebviewPlatform::CreateGraphicsContext,
                          &WebviewPlatform::EnsureDispatcherQueue}) {
    if (const auto done = (platform.get()->*step)(); !done) {
      return std::unexpected(done.error());
    }
  }
  return platform;
}

StartResult<void> WebviewPlatform::InitializeWindowsRuntime() {
  rohelper_ = std::make_unique<rx::RoHelper>(RO_INIT_SINGLETHREADED);
  if (FAILED(rohelper_->status())) {
    return StartFailure(start_step::kWindowsRuntime, rohelper_->failed_call(),
                        rohelper_->status());
  }
  return {};
}

StartResult<void> WebviewPlatform::CheckGraphicsCapture() {
  winrt::com_ptr<
      ABI::Windows::Graphics::Capture::IGraphicsCaptureSessionStatics>
      statics;
  boolean is_supported = false;
  HRESULT hr = rohelper_->GetActivationFactory(
      RuntimeClass_Windows_Graphics_Capture_GraphicsCaptureSession,
      __uuidof(ABI::Windows::Graphics::Capture::IGraphicsCaptureSessionStatics),
      statics.put_void());
  if (SUCCEEDED(hr)) {
    hr = statics->IsSupported(&is_supported);
  }
  if (FAILED(hr) || !is_supported) {
    return StartFailure(start_step::kGraphicsCapture, "IsSupported", hr);
  }
  return {};
}

StartResult<void> WebviewPlatform::CreateGraphicsContext() {
  auto context = GraphicsContext::Create(rohelper_.get());
  if (!context) {
    return std::unexpected(context.error());
  }
  graphics_context_ = std::move(*context);
  return {};
}

StartResult<void> WebviewPlatform::EnsureDispatcherQueue() {
  winrt::com_ptr<ABI::Windows::System::IDispatcherQueueStatics> statics;

  HRESULT hr = rohelper_->GetActivationFactory(
      RuntimeClass_Windows_System_DispatcherQueue,
      __uuidof(ABI::Windows::System::IDispatcherQueueStatics),
      statics.put_void());
  if (SUCCEEDED(hr)) {
    hr = statics->GetForCurrentThread(dispatcher_queue_.put());
  }
  if (FAILED(hr)) {
    return StartFailure(start_step::kDispatcherQueue,
                        "DispatcherQueue::GetForCurrentThread", hr);
  }
  // A thread has one dispatcher queue, so use the one that is there.
  if (dispatcher_queue_) {
    return {};
  }

  const DispatcherQueueOptions options{sizeof(DispatcherQueueOptions),
                                       DQTYPE_THREAD_CURRENT, DQTAT_COM_STA};
  hr = rohelper_->CreateDispatcherQueueController(
      options, dispatcher_queue_controller_.put());
  if (FAILED(hr)) {
    return StartFailure(start_step::kDispatcherQueue,
                        "CreateDispatcherQueueController", hr);
  }
  return {};
}

// static
std::optional<std::wstring> WebviewPlatform::GetDefaultDataDirectory() {
  PWSTR path_tmp;
  if (!SUCCEEDED(
          SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path_tmp))) {
    return std::nullopt;
  }
  auto path = std::filesystem::path(path_tmp);
  CoTaskMemFree(path_tmp);

  wchar_t filename[MAX_PATH];
  GetModuleFileName(nullptr, filename, MAX_PATH);
  path /= "flutter_webview_windows";
  path /= std::filesystem::path(filename).stem();

  return path.wstring();
}
