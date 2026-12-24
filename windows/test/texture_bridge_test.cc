// Captures a visual, as the plugin does with a webview.
#include "texture_bridge.h"

#include <gtest/gtest.h>
#include <windows.ui.composition.h>

#include <functional>

#include "webview_platform.h"

namespace composition = ABI::Windows::UI::Composition;

namespace {

class TestBridge : public TextureBridge {
 public:
  TestBridge(
      GraphicsContext* graphics_context,
      winrt::com_ptr<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>
          capture_item)
      : TextureBridge(graphics_context, std::move(capture_item)) {}
};

// Handles messages until |done|, but not for longer than ten seconds.
bool PumpUntil(const std::function<bool()>& done) {
  const auto end = GetTickCount64() + 10000;
  while (!done()) {
    if (GetTickCount64() > end) {
      return false;
    }
    MSG message;
    while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
      DispatchMessage(&message);
    }
    Sleep(1);
  }
  return true;
}

DWORD CountHandles() {
  DWORD count = 0;
  GetProcessHandleCount(GetCurrentProcess(), &count);
  return count;
}

}  // namespace

class TextureBridgeTest : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
    auto platform = WebviewPlatform::Create();
    ASSERT_TRUE(platform) << platform.error().message();
    platform_ = std::move(*platform);
    auto compositor = graphics_context()->CreateCompositor();
    ASSERT_TRUE(compositor) << compositor.error().message();

    winrt::com_ptr<composition::ISpriteVisual> sprite;
    winrt::com_ptr<composition::ICompositionColorBrush> brush;
    (*compositor)->CreateSpriteVisual(sprite.put());
    (*compositor)->CreateColorBrushWithColor({255, 255, 0, 0}, brush.put());
    sprite->put_Brush(brush.try_as<composition::ICompositionBrush>().get());
    visual_ = sprite.try_as<composition::IVisual>();
    visual_->put_IsVisible(true);
    visual_->put_Size({64, 64});

    auto item =
        graphics_context()->CreateGraphicsCaptureItemFromVisual(visual_.get());
    ASSERT_TRUE(item) << item.error().message();
    bridge_ = std::make_unique<TestBridge>(graphics_context(), *item);
    bridge_->SetOnFrameAvailable([this] { has_frame_ = true; });
  }

  void TearDown() override {
    bridge_ = nullptr;
    visual_ = nullptr;
    platform_ = nullptr;
    CoUninitialize();
  }

  GraphicsContext* graphics_context() { return platform_->graphics_context(); }

  bool WaitForFrame() {
    has_frame_ = false;
    return PumpUntil([this] { return has_frame_; });
  }

  std::shared_ptr<WebviewPlatform> platform_;
  winrt::com_ptr<composition::IVisual> visual_;
  std::unique_ptr<TestBridge> bridge_;
  bool has_frame_ = false;
};

TEST_F(TextureBridgeTest, SaysWhyItCannotStartAndStartsOnceItCan) {
  visual_->put_Size({0, 0});
  StartResult<void> started;
  ASSERT_TRUE(PumpUntil([&] {
    started = bridge_->Start();
    bridge_->Stop();
    return !started;
  }));
  EXPECT_STREQ(started.error().step.name, "capture");
  EXPECT_EQ(started.error().message(),
            "Capturing the webview failed "
            "(Direct3D11CaptureFramePool::Create: HRESULT 0x80070057).");

  visual_->put_Size({64, 64});
  EXPECT_TRUE(PumpUntil([&] { return bridge_->Start().has_value(); }));
  EXPECT_TRUE(WaitForFrame());
}

TEST_F(TextureBridgeTest, LeavesNoHandlesBehind) {
  const auto capture = [this] {
    ASSERT_TRUE(bridge_->Start());
    EXPECT_TRUE(WaitForFrame());
    bridge_->Stop();
  };
  for (int i = 0; i < 5; ++i) {
    capture();
  }
  const auto before = CountHandles();
  constexpr DWORD kCaptures = 20;
  for (DWORD i = 0; i < kCaptures; ++i) {
    capture();
  }
  // Each of them used to leave nine.
  EXPECT_LT(CountHandles(), before + kCaptures);
}
