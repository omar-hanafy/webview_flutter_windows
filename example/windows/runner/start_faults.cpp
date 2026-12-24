#include "start_faults.h"

#include <DispatcherQueue.h>
#include <d3d11on12.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <flutter/encodable_value.h>
#include <windows.h>
#include <windows.system.h>
#include <wrl.h>

#include <cstdint>
#include <cstring>
#include <string>

using Microsoft::WRL::ComPtr;

namespace {

// What the plugin gets instead of a Direct3D 11 device: this error, also for a
// software device unless |g_software_works| is set, ...
HRESULT g_failure = S_OK;
bool g_software_works = false;
// ... or a device on top of this one, which can be removed.
ComPtr<ID3D12Device5> g_removable_device;

// The dispatcher queue that another plugin could have created, and its
// shutdown.
ComPtr<ABI::Windows::System::IDispatcherQueueController> g_queue_controller;
ComPtr<ABI::Windows::Foundation::IAsyncAction> g_queue_shutdown;

// The plugin calls this instead of D3D11CreateDevice().
HRESULT WINAPI CreateDevice(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type,
                            HMODULE software, UINT flags,
                            const D3D_FEATURE_LEVEL* levels, UINT level_count,
                            UINT sdk_version, ID3D11Device** device,
                            D3D_FEATURE_LEVEL* level,
                            ID3D11DeviceContext** context) {
  if (FAILED(g_failure) &&
      !(g_software_works && type == D3D_DRIVER_TYPE_WARP)) {
    return g_failure;
  }
  if (!g_removable_device) {
    return D3D11CreateDevice(adapter, type, software, flags, levels,
                             level_count, sdk_version, device, level, context);
  }
  const D3D12_COMMAND_QUEUE_DESC desc = {};
  ComPtr<ID3D12CommandQueue> commands;
  const HRESULT hr =
      g_removable_device->CreateCommandQueue(&desc, IID_PPV_ARGS(&commands));
  if (FAILED(hr)) {
    return hr;
  }
  IUnknown* queues[] = {commands.Get()};
  // Without the second flag, a thread of Direct3D 11 on 12 ends the app if the
  // device is removed while that thread works. The driver of a graphics card
  // has no part in that.
  return D3D11On12CreateDevice(
      g_removable_device.Get(),
      D3D11_CREATE_DEVICE_BGRA_SUPPORT |
          D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS,
      nullptr, 0, queues, 1, 0, device, context, level);
}

// Windows keeps the address of every function that a DLL imports in a table
// inside that DLL. Changing the entry reaches the finished plugin, and nobody
// else who uses Direct3D, like Flutter.
HRESULT ReplaceD3D11CreateDevice() {
  auto* plugin = reinterpret_cast<BYTE*>(
      GetModuleHandle(L"webview_flutter_windows_plugin.dll"));
  if (!plugin) {
    return HRESULT_FROM_WIN32(GetLastError());
  }
  const auto* dos_header = reinterpret_cast<IMAGE_DOS_HEADER*>(plugin);
  const auto* header =
      reinterpret_cast<IMAGE_NT_HEADERS*>(plugin + dos_header->e_lfanew);
  const auto& imports =
      header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  for (const auto* dll = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(
           plugin + imports.VirtualAddress);
       dll->Name; ++dll) {
    const auto* name =
        reinterpret_cast<IMAGE_THUNK_DATA*>(plugin + dll->OriginalFirstThunk);
    auto* entry = reinterpret_cast<IMAGE_THUNK_DATA*>(plugin + dll->FirstThunk);
    for (; name->u1.AddressOfData; ++name, ++entry) {
      if (IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal) ||
          strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(plugin +
                                                         name->u1.AddressOfData)
                     ->Name,
                 "D3D11CreateDevice") != 0) {
        continue;
      }
      DWORD protection = 0;
      if (!VirtualProtect(entry, sizeof(*entry), PAGE_READWRITE, &protection)) {
        return HRESULT_FROM_WIN32(GetLastError());
      }
      entry->u1.Function = reinterpret_cast<ULONG_PTR>(&CreateDevice);
      VirtualProtect(entry, sizeof(*entry), protection, &protection);
      return S_OK;
    }
  }
  return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
}

HRESULT FailDirect3D(HRESULT failure, bool software_works) {
  g_failure = failure;
  g_software_works = software_works;
  return ReplaceD3D11CreateDevice();
}

HRESULT UseRemovableDevice() {
  ComPtr<IDXGIFactory4> factory;
  ComPtr<IDXGIAdapter> adapter;
  HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
  if (SUCCEEDED(hr)) {
    hr = factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter));
  }
  if (SUCCEEDED(hr)) {
    hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                           IID_PPV_ARGS(&g_removable_device));
  }
  return SUCCEEDED(hr) ? ReplaceD3D11CreateDevice() : hr;
}

// Does what an update of the graphics driver does. Later requests get a normal
// device.
HRESULT RemoveDevice() {
  g_removable_device->RemoveDevice();
  const HRESULT reason = g_removable_device->GetDeviceRemovedReason();
  g_removable_device = nullptr;
  return FAILED(reason) ? S_OK : E_FAIL;
}

HRESULT RepairDirect3D() {
  g_failure = S_OK;
  g_removable_device = nullptr;
  return S_OK;
}

// Whether Flutter draws on a graphics card. Without one, the first adapter is
// the Microsoft Basic Render Driver, which Windows documents by these numbers.
bool HasGraphicsCard() {
  ComPtr<IDXGIFactory1> factory;
  ComPtr<IDXGIAdapter> adapter;
  DXGI_ADAPTER_DESC desc = {};
  return SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
         SUCCEEDED(factory->EnumAdapters(0, &adapter)) &&
         SUCCEEDED(adapter->GetDesc(&desc)) &&
         !(desc.VendorId == 0x1414 && desc.DeviceId == 0x8C);
}

bool HasDispatcherQueue() {
  ComPtr<ABI::Windows::System::IDispatcherQueueStatics> statics;
  ComPtr<ABI::Windows::System::IDispatcherQueue> queue;
  return SUCCEEDED(Windows::Foundation::GetActivationFactory(
             Microsoft::WRL::Wrappers::HStringReference(
                 RuntimeClass_Windows_System_DispatcherQueue)
                 .Get(),
             &statics)) &&
         SUCCEEDED(statics->GetForCurrentThread(&queue)) && queue;
}

HRESULT CreateDispatcherQueue() {
  return CreateDispatcherQueueController(
      {sizeof(DispatcherQueueOptions), DQTYPE_THREAD_CURRENT, DQTAT_COM_STA},
      &g_queue_controller);
}

HRESULT ShutDownDispatcherQueue() {
  return g_queue_controller->ShutdownQueueAsync(&g_queue_shutdown);
}

// Lets go of the queue once its shutdown is complete. Windows Server 2022 ends
// the app if the owner does that earlier. There the thread can also have the
// queue for longer than that, so this asks the shutdown and not the thread.
bool DispatcherQueueIsShutDown() {
  ComPtr<IAsyncInfo> info;
  AsyncStatus status = AsyncStatus::Started;
  if (FAILED(g_queue_shutdown.As(&info)) || FAILED(info->get_Status(&status)) ||
      status != AsyncStatus::Completed) {
    return false;
  }
  g_queue_shutdown = nullptr;
  g_queue_controller = nullptr;
  return true;
}

}  // namespace

bool HandleStartFault(const flutter::MethodCall<>& call,
                      flutter::MethodResult<>& result) {
  const std::string& name = call.method_name();
  if (name == "hasDispatcherQueue") {
    result.Success(flutter::EncodableValue(HasDispatcherQueue()));
    return true;
  }
  if (name == "dispatcherQueueIsShutDown") {
    result.Success(flutter::EncodableValue(DispatcherQueueIsShutDown()));
    return true;
  }
  if (name == "hasGraphicsCard") {
    result.Success(flutter::EncodableValue(HasGraphicsCard()));
    return true;
  }

  HRESULT hr = S_OK;
  if (name == "failDirect3D") {
    hr = FailDirect3D(static_cast<HRESULT>(call.arguments()->LongValue()),
                      false);
  } else if (name == "failHardwareDirect3D") {
    hr =
        FailDirect3D(static_cast<HRESULT>(call.arguments()->LongValue()), true);
  } else if (name == "useRemovableDevice") {
    hr = UseRemovableDevice();
  } else if (name == "removeDevice") {
    hr = RemoveDevice();
  } else if (name == "repairDirect3D") {
    hr = RepairDirect3D();
  } else if (name == "createDispatcherQueue") {
    hr = CreateDispatcherQueue();
  } else if (name == "shutDownDispatcherQueue") {
    hr = ShutDownDispatcherQueue();
  } else {
    return false;
  }
  if (FAILED(hr)) {
    result.Error("start_fault_failed", name + " failed",
                 flutter::EncodableValue(
                     static_cast<int64_t>(static_cast<uint32_t>(hr))));
  } else {
    result.Success();
  }
  return true;
}
