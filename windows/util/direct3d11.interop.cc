#include "direct3d11.interop.h"

#include "../start_error.h"

namespace util {

HRESULT CreateDirect3D11DeviceFromDXGIDevice(IDXGIDevice* dxgiDevice,
                                             IInspectable** graphicsDevice) {
  using Function = HRESULT(WINAPI*)(IDXGIDevice*, IInspectable**);
  const auto module = GetModuleHandle(L"d3d11.dll");
  const auto function = reinterpret_cast<Function>(
      module ? GetProcAddress(module, "CreateDirect3D11DeviceFromDXGIDevice")
             : nullptr);
  return function ? function(dxgiDevice, graphicsDevice) : LastErrorResult();
}

}  // namespace util
