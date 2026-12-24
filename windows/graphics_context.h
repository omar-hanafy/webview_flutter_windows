#pragma once

#include <D3d11.h>
#include <d3d11_4.h>
#include <windows.graphics.capture.h>
#include <windows.ui.composition.h>
#include <winrt/Windows.Foundation.h>

#include <memory>

#include "start_error.h"
#include "util/rohelper.h"

class GraphicsContext {
 public:
  // |rohelper| must outlive the context.
  [[nodiscard]] static StartResult<std::unique_ptr<GraphicsContext>> Create(
      rx::RoHelper* rohelper);
  ~GraphicsContext();

  ABI::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice* device() const {
    return device_winrt_.get();
  }
  ID3D11Device* d3d_device() const { return device_.get(); }
  ID3D11DeviceContext* d3d_device_context() const {
    return device_context_.get();
  }

  // Windows removes a device when its driver crashes or is updated, for
  // example. It never comes back, only a new device works.
  bool IsDeviceRemoved() const;

  // Needs a dispatcher queue on the calling thread.
  [[nodiscard]] StartResult<
      winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor>>
  CreateCompositor() const;

  [[nodiscard]] StartResult<
      winrt::com_ptr<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>>
  CreateGraphicsCaptureItemFromVisual(
      ABI::Windows::UI::Composition::IVisual* visual) const;

  [[nodiscard]] StartResult<winrt::com_ptr<
      ABI::Windows::Graphics::Capture::IDirect3D11CaptureFramePool>>
  CreateCaptureFramePool(
      ABI::Windows::Graphics::DirectX::DirectXPixelFormat pixelFormat,
      INT32 numberOfBuffers, ABI::Windows::Graphics::SizeInt32 size) const;

 private:
  explicit GraphicsContext(rx::RoHelper* rohelper) : rohelper_(rohelper) {}

  void WatchDevice();

  rx::RoHelper* rohelper_;
  winrt::com_ptr<ABI::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice>
      device_winrt_;
  winrt::com_ptr<ID3D11Device> device_{nullptr};
  winrt::com_ptr<ID3D11DeviceContext> device_context_{nullptr};
  // Windows signals this event when it removes the device.
  winrt::handle device_removed_;
  DWORD device_removed_cookie_ = 0;
  winrt::com_ptr<ID3D11Device4> watched_device_;
};
