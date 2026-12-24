// Runs the platform checks on real Windows, with one function failing at a
// time. The plugin has no hook for this: CMakeLists.txt compiles the files that
// look functions up at run time with GetProcAddress=TestGetProcAddress, and the
// linker takes the D3D11CreateDevice below before the one of d3d11.dll.
#include "webview_platform.h"

#include <DispatcherQueue.h>
#include <gtest/gtest.h>
#include <windows.graphics.capture.h>
#include <windows.system.h>
#include <winrt/Windows.System.h>
#include <wrl.h>

#include <map>
#include <string>
#include <string_view>

namespace {

// Takes the place of what GetProcAddress finds. Null for a missing function.
std::map<std::string, void*> g_functions;
// What creating a hardware device returns, what it returns with video support,
// and what a software device does.
HRESULT g_hardware_device = S_OK;
HRESULT g_video_device = S_OK;
HRESULT g_software_device = S_OK;
// A class that this version of Windows does not have.
std::wstring_view g_missing_class;

HRESULT WINAPI OutOfMemory(RO_INIT_TYPE) { return E_OUTOFMEMORY; }

HRESULT WINAPI NoQueue(DispatcherQueueOptions,
                       ABI::Windows::System::IDispatcherQueueController**) {
  return E_ACCESSDENIED;
}

HRESULT WINAPI NoWinRtDevice(IDXGIDevice*, IInspectable**) {
  return E_NOINTERFACE;
}

HRESULT WINAPI FactoryWithoutMissingClass(HSTRING name, REFIID iid,
                                          void** factory) {
  return WindowsGetStringRawBuffer(name, nullptr) == g_missing_class
             ? REGDB_E_CLASSNOTREG
             : RoGetActivationFactory(name, iid, factory);
}

class UnsupportedCapture
    : public Microsoft::WRL::RuntimeClass<
          Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::WinRtClassicComMix>,
          ABI::Windows::Graphics::Capture::IGraphicsCaptureSessionStatics> {
 public:
  STDMETHODIMP IsSupported(boolean* result) override {
    *result = false;
    return S_OK;
  }
  STDMETHODIMP GetIids(ULONG*, IID**) override { return E_NOTIMPL; }
  STDMETHODIMP GetRuntimeClassName(HSTRING*) override { return E_NOTIMPL; }
  STDMETHODIMP GetTrustLevel(TrustLevel*) override { return E_NOTIMPL; }
};

HRESULT WINAPI FactoryWithUnsupportedCapture(HSTRING name, REFIID iid,
                                             void** factory) {
  return std::wstring_view(WindowsGetStringRawBuffer(name, nullptr)) ==
                 RuntimeClass_Windows_Graphics_Capture_GraphicsCaptureSession
             ? Microsoft::WRL::Make<UnsupportedCapture>().CopyTo(iid, factory)
             : RoGetActivationFactory(name, iid, factory);
}

template <typename Function>
void Replace(const char* name, Function* function) {
  g_functions[name] = reinterpret_cast<void*>(function);
}

void RemoveClass(std::wstring_view name) {
  g_missing_class = name;
  Replace("RoGetActivationFactory", &FactoryWithoutMissingClass);
}

void RepairWindows() {
  g_functions.clear();
  g_hardware_device = g_video_device = g_software_device = S_OK;
}

bool ThreadHasQueue() {
  return winrt::Windows::System::DispatcherQueue::GetForCurrentThread() !=
         nullptr;
}

// Everything that a webview needs before its environment.
StartResult<winrt::com_ptr<ABI::Windows::UI::Composition::ICompositor>>
CreateCompositor() {
  const auto platform = WebviewPlatform::Create();
  if (!platform) {
    return std::unexpected(platform.error());
  }
  return (*platform)->graphics_context()->CreateCompositor();
}

}  // namespace

extern "C" FARPROC WINAPI TestGetProcAddress(HMODULE module, LPCSTR name) {
  const auto replaced = g_functions.find(name);
  if (replaced == g_functions.end()) {
    return GetProcAddress(module, name);
  }
  SetLastError(ERROR_PROC_NOT_FOUND);
  return reinterpret_cast<FARPROC>(replaced->second);
}

extern "C" HRESULT WINAPI
D3D11CreateDevice(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software,
                  UINT flags, const D3D_FEATURE_LEVEL* levels, UINT level_count,
                  UINT sdk_version, ID3D11Device** device,
                  D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context) {
  HRESULT hr =
      type == D3D_DRIVER_TYPE_HARDWARE ? g_hardware_device : g_software_device;
  if (SUCCEEDED(hr) && type == D3D_DRIVER_TYPE_HARDWARE &&
      (flags & D3D11_CREATE_DEVICE_VIDEO_SUPPORT)) {
    hr = g_video_device;
  }
  if (FAILED(hr)) {
    return hr;
  }
  const auto create = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(
      GetProcAddress(LoadLibraryW(L"d3d11.dll"), "D3D11CreateDevice"));
  return create(adapter, type, software, flags, levels, level_count,
                sdk_version, device, level, context);
}

class WebviewPlatformTest : public testing::Test {
 protected:
  void SetUp() override {
    // As the runner of a Flutter app does.
    ASSERT_TRUE(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
    ASSERT_FALSE(ThreadHasQueue());
  }

  void TearDown() override {
    RepairWindows();
    EXPECT_FALSE(ThreadHasQueue());
    CoUninitialize();
  }
};

struct Failure {
  const char* name;
  void (*arrange)();
  const char* step;
  const char* message;
};

// Names the case in the list of tests.
void PrintTo(const Failure& failure, std::ostream* out) {
  *out << failure.name;
}

class WebviewPlatformFailureTest : public WebviewPlatformTest,
                                   public testing::WithParamInterface<Failure> {
};

TEST_P(WebviewPlatformFailureTest, NamesTheCauseAndIsGoneWithIt) {
  GetParam().arrange();
  const auto failed = CreateCompositor();
  ASSERT_FALSE(failed);
  EXPECT_STREQ(failed.error().step.code, "unsupported_platform");
  EXPECT_STREQ(failed.error().step.name, GetParam().step);
  EXPECT_EQ(failed.error().message(), GetParam().message);
  EXPECT_FALSE(ThreadHasQueue());

  RepairWindows();
  const auto compositor = CreateCompositor();
  ASSERT_TRUE(compositor) << compositor.error().message();
}

INSTANTIATE_TEST_SUITE_P(
    , WebviewPlatformFailureTest,
    testing::Values(
        Failure{"MissingFunction",
                [] { g_functions["RoGetActivationFactory"] = nullptr; },
                "windowsRuntime",
                "Initializing the Windows Runtime failed "
                "(RoGetActivationFactory: HRESULT 0x8007007F)."},
        Failure{"RoInitialize", [] { Replace("RoInitialize", &OutOfMemory); },
                "windowsRuntime",
                "Initializing the Windows Runtime failed "
                "(RoInitialize: HRESULT 0x8007000E)."},
        Failure{
            "MissingCaptureClass",
            [] {
              RemoveClass(
                  RuntimeClass_Windows_Graphics_Capture_GraphicsCaptureSession);
            },
            "graphicsCapture",
            "Windows::Graphics::Capture::GraphicsCaptureSession is not "
            "supported (IsSupported: HRESULT 0x80040154)."},
        Failure{"UnsupportedCapture",
                [] {
                  Replace("RoGetActivationFactory",
                          &FactoryWithUnsupportedCapture);
                },
                "graphicsCapture",
                "Windows::Graphics::Capture::GraphicsCaptureSession is not "
                "supported (IsSupported returned false)."},
        Failure{"Direct3D",
                [] {
                  g_hardware_device = DXGI_ERROR_UNSUPPORTED;
                  g_software_device = E_FAIL;
                },
                "direct3d11",
                "Creating the Direct3D 11 device failed "
                "(D3D11CreateDevice: HRESULT 0x80004005)."},
        Failure{"WinRtDevice",
                [] {
                  Replace("CreateDirect3D11DeviceFromDXGIDevice",
                          &NoWinRtDevice);
                },
                "direct3d11",
                "Creating the Direct3D 11 device failed "
                "(CreateDirect3D11DeviceFromDXGIDevice: HRESULT 0x80004002)."},
        Failure{
            "MissingQueueClass",
            [] { RemoveClass(RuntimeClass_Windows_System_DispatcherQueue); },
            "dispatcherQueue",
            "Initializing the UI thread dispatcher queue failed "
            "(DispatcherQueue::GetForCurrentThread: HRESULT 0x80040154)."},
        Failure{"DispatcherQueue",
                [] { Replace("CreateDispatcherQueueController", &NoQueue); },
                "dispatcherQueue",
                "Initializing the UI thread dispatcher queue failed "
                "(CreateDispatcherQueueController: HRESULT 0x80070005)."},
        Failure{
            "Compositor",
            [] { RemoveClass(RuntimeClass_Windows_UI_Composition_Compositor); },
            "compositor",
            "Creating the compositor failed "
            "(Windows.UI.Composition.Compositor: HRESULT 0x80040154)."}),
    [](const auto& info) { return info.param.name; });

TEST_F(WebviewPlatformTest, KeepsTheQueueWhenItsCreatorIsGone) {
  auto creator = WebviewPlatform::Create();
  ASSERT_TRUE(creator) << creator.error().message();
  auto platform = WebviewPlatform::Create();
  ASSERT_TRUE(platform) << platform.error().message();

  creator->reset();
  EXPECT_TRUE(ThreadHasQueue());
  EXPECT_TRUE((*platform)->graphics_context()->CreateCompositor());

  // The thread is as free for others as it was before.
  platform->reset();
  EXPECT_FALSE(ThreadHasQueue());
  EXPECT_TRUE(WebviewPlatform::Create());
}

TEST_F(WebviewPlatformTest, UsesTheQueueOfAnotherPlugin) {
  winrt::com_ptr<ABI::Windows::System::IDispatcherQueueController> other;
  ASSERT_EQ(
      CreateDispatcherQueueController({sizeof(DispatcherQueueOptions),
                                       DQTYPE_THREAD_CURRENT, DQTAT_COM_STA},
                                      other.put()),
      S_OK);
  auto platform = WebviewPlatform::Create();
  ASSERT_TRUE(platform) << platform.error().message();

  other = nullptr;
  EXPECT_TRUE((*platform)->graphics_context()->CreateCompositor());
}

TEST_F(WebviewPlatformTest, UsesHardwareWithoutVideoSupport) {
  g_video_device = DXGI_ERROR_UNSUPPORTED;
  g_software_device = E_FAIL;
  const auto platform = WebviewPlatform::Create();
  ASSERT_TRUE(platform) << platform.error().message();
}

TEST_F(WebviewPlatformTest, UsesASoftwareDeviceWithoutHardware) {
  g_hardware_device = DXGI_ERROR_UNSUPPORTED;
  const auto platform = WebviewPlatform::Create();
  ASSERT_TRUE(platform) << platform.error().message();
}
