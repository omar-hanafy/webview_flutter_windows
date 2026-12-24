#pragma once

#include <D3d11.h>
#include <winrt/base.h>

// Creates a Direct3D 11 device, in software only if there is no graphics card.
// Flutter draws on the card and cannot show what a software device paints.
inline HRESULT CreateD3DDevice(winrt::com_ptr<ID3D11Device>& device) {
  const auto create = [&device](D3D_DRIVER_TYPE type, UINT flags) {
    return D3D11CreateDevice(nullptr, type, nullptr, flags, nullptr, 0,
                             D3D11_SDK_VERSION, device.put(), nullptr, nullptr);
  };

  HRESULT hr =
      create(D3D_DRIVER_TYPE_HARDWARE, D3D11_CREATE_DEVICE_BGRA_SUPPORT |
                                           D3D11_CREATE_DEVICE_VIDEO_SUPPORT);
  // Some drivers have no video support, and the software device never has.
  if (hr == DXGI_ERROR_UNSUPPORTED) {
    hr = create(D3D_DRIVER_TYPE_HARDWARE, D3D11_CREATE_DEVICE_BGRA_SUPPORT);
  }
  if (hr == DXGI_ERROR_UNSUPPORTED) {
    hr = create(D3D_DRIVER_TYPE_WARP, D3D11_CREATE_DEVICE_BGRA_SUPPORT);
  }
  return hr;
}
