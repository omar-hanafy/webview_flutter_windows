#include "graphics_context.h"

#include "util/d3dutil.h"
#include "util/direct3d11.interop.h"

// static
StartResult<std::unique_ptr<GraphicsContext>> GraphicsContext::Create(
    rx::RoHelper* rohelper) {
  std::unique_ptr<GraphicsContext> context(new GraphicsContext(rohelper));

  if (const HRESULT hr = CreateD3DDevice(context->device_); FAILED(hr)) {
    return StartFailure(start_step::kDirect3D11, "D3D11CreateDevice", hr);
  }
  context->device_->GetImmediateContext(context->device_context_.put());
  context->WatchDevice();

  if (const HRESULT hr = util::CreateDirect3D11DeviceFromDXGIDevice(
          context->device_.try_as<IDXGIDevice>().get(),
          reinterpret_cast<IInspectable**>(context->device_winrt_.put()));
      FAILED(hr)) {
    return StartFailure(start_step::kDirect3D11,
                        "CreateDirect3D11DeviceFromDXGIDevice", hr);
  }
  return context;
}

GraphicsContext::~GraphicsContext() {
  // Others can keep the device for longer than the event exists.
  if (watched_device_) {
    watched_device_->UnregisterDeviceRemoved(device_removed_cookie_);
  }
}

void GraphicsContext::WatchDevice() {
  device_removed_.attach(CreateEventW(nullptr, TRUE, FALSE, nullptr));
  auto device = device_.try_as<ID3D11Device4>();
  if (device && device_removed_ &&
      SUCCEEDED(device->RegisterDeviceRemovedEvent(device_removed_.get(),
                                                   &device_removed_cookie_))) {
    watched_device_ = std::move(device);
  }
}

bool GraphicsContext::IsDeviceRemoved() const {
  // The device itself doesn't know until a call has reached its driver.
  return (device_removed_ &&
          WaitForSingleObject(device_removed_.get(), 0) == WAIT_OBJECT_0) ||
         FAILED(device_->GetDeviceRemovedReason());
}

StartResult<winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor>>
GraphicsContext::CreateCompositor() const {
  winrt::com_ptr<IActivationFactory> factory;
  winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor> compositor;
  HRESULT hr = rohelper_->GetActivationFactory(
      RuntimeClass_Windows_UI_Composition_Compositor,
      __uuidof(IActivationFactory), factory.put_void());
  if (SUCCEEDED(hr)) {
    hr = factory->ActivateInstance(
        reinterpret_cast<IInspectable**>(compositor.put()));
  }
  if (FAILED(hr)) {
    return StartFailure(start_step::kCompositor,
                        "Windows.UI.Composition.Compositor", hr);
  }
  return compositor;
}

StartResult<
    winrt::com_ptr<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>>
GraphicsContext::CreateGraphicsCaptureItemFromVisual(
    ABI::Windows::UI::Composition::IVisual* visual) const {
  winrt::com_ptr<ABI::Windows::Graphics::Capture::IGraphicsCaptureItemStatics>
      statics;
  winrt::com_ptr<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem> item;
  HRESULT hr = rohelper_->GetActivationFactory(
      RuntimeClass_Windows_Graphics_Capture_GraphicsCaptureItem,
      __uuidof(ABI::Windows::Graphics::Capture::IGraphicsCaptureItemStatics),
      statics.put_void());
  if (SUCCEEDED(hr)) {
    hr = statics->CreateFromVisual(visual, item.put());
  }
  if (FAILED(hr)) {
    return StartFailure(start_step::kCapture,
                        "GraphicsCaptureItem::CreateFromVisual", hr);
  }
  return item;
}

StartResult<winrt::com_ptr<
    ABI::Windows::Graphics::Capture::IDirect3D11CaptureFramePool>>
GraphicsContext::CreateCaptureFramePool(
    ABI::Windows::Graphics::DirectX::DirectXPixelFormat pixelFormat,
    INT32 numberOfBuffers, ABI::Windows::Graphics::SizeInt32 size) const {
  winrt::com_ptr<
      ABI::Windows::Graphics::Capture::IDirect3D11CaptureFramePoolStatics>
      statics;
  winrt::com_ptr<ABI::Windows::Graphics::Capture::IDirect3D11CaptureFramePool>
      frame_pool;
  HRESULT hr = rohelper_->GetActivationFactory(
      RuntimeClass_Windows_Graphics_Capture_Direct3D11CaptureFramePool,
      __uuidof(
          ABI::Windows::Graphics::Capture::IDirect3D11CaptureFramePoolStatics),
      statics.put_void());
  if (SUCCEEDED(hr)) {
    hr = statics->Create(device(), pixelFormat, numberOfBuffers, size,
                         frame_pool.put());
  }
  if (FAILED(hr)) {
    return StartFailure(start_step::kCapture,
                        "Direct3D11CaptureFramePool::Create", hr);
  }
  return frame_pool;
}
