#pragma once

#include <D3d11.h>
#include <winrt/base.h>

// Creates a Direct3D 11 device, in software if there is no hardware device.
inline HRESULT CreateD3DDevice(winrt::com_ptr<ID3D11Device>& device) {
  const auto create = [&device](D3D_DRIVER_TYPE type) {
    return D3D11CreateDevice(
        nullptr, type, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
        nullptr, 0, D3D11_SDK_VERSION, device.put(), nullptr, nullptr);
  };

  const HRESULT hr = create(D3D_DRIVER_TYPE_HARDWARE);
  return hr == DXGI_ERROR_UNSUPPORTED ? create(D3D_DRIVER_TYPE_WARP) : hr;
}
