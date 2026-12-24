#pragma once

#include <flutter/texture_registrar.h>

#include <memory>

#include "texture_bridge.h"

class TextureBridgeGpu : public TextureBridge {
 public:
  // |graphics_context| must outlive the last call of Close().
  [[nodiscard]] static StartResult<std::shared_ptr<TextureBridgeGpu>> Create(
      GraphicsContext* graphics_context,
      ABI::Windows::UI::Composition::IVisual* visual);

  const FlutterDesktopGpuSurfaceDescriptor* GetSurfaceDescriptor(size_t width,
                                                                 size_t height);

 protected:
  void StopInternal() override;

 private:
  TextureBridgeGpu(
      GraphicsContext* graphics_context,
      winrt::com_ptr<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>
          capture_item);

  FlutterDesktopGpuSurfaceDescriptor surface_descriptor_ = {};
  Size surface_size_ = {0, 0};
  winrt::com_ptr<ID3D11Texture2D> surface_{nullptr};
  winrt::com_ptr<IDXGIResource> dxgi_surface_;

  void ProcessFrame(winrt::com_ptr<ID3D11Texture2D> src_texture);
  void EnsureSurface(uint32_t width, uint32_t height);
};
