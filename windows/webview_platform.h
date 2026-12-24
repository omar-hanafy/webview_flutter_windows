#pragma once

#include <winrt/base.h>

#include <memory>
#include <optional>
#include <string>

#include "graphics_context.h"
#include "start_error.h"
#include "util/rohelper.h"

// What the webviews of a Flutter engine need from Windows: the Windows Runtime,
// graphics capture, a Direct3D 11 device and a dispatcher queue on the thread.
// A platform exists only when all of it is there, and it keeps what can go
// away.
class WebviewPlatform {
 public:
  // Checks everything on the calling thread, which has to pump messages.
  [[nodiscard]] static StartResult<std::shared_ptr<WebviewPlatform>> Create();

  static std::optional<std::wstring> GetDefaultDataDirectory();

  GraphicsContext* graphics_context() const { return graphics_context_.get(); }

 private:
  WebviewPlatform() = default;

  [[nodiscard]] StartResult<void> InitializeWindowsRuntime();
  [[nodiscard]] StartResult<void> CheckGraphicsCapture();
  [[nodiscard]] StartResult<void> CreateGraphicsContext();
  [[nodiscard]] StartResult<void> EnsureDispatcherQueue();

  // Declared in the order they are created, so that the runtime goes last.
  std::unique_ptr<rx::RoHelper> rohelper_;
  std::unique_ptr<GraphicsContext> graphics_context_;
  // One of these keeps the queue: the controller if the thread had none yet,
  // otherwise a reference. The thread loses its queue with the last reference,
  // and whoever created it may close first, like another Flutter engine.
  winrt::com_ptr<ABI::Windows::System::IDispatcherQueueController>
      dispatcher_queue_controller_;
  winrt::com_ptr<ABI::Windows::System::IDispatcherQueue> dispatcher_queue_;
};
