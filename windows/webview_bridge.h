#pragma once

#include <flutter/event_channel.h>
#include <flutter/method_channel.h>
#include <flutter/standard_method_codec.h>
#include <flutter/texture_registrar.h>

#include <memory>

#include "start_error.h"
#include "texture_bridge_gpu.h"
#include "webview.h"

// The plugin's channel. Every webview adds "/<texture id>" and
// "/<texture id>/events". The name must match lib/src/webview.dart.
constexpr char kChannelName[] = "webview_flutter_windows";

// Answers a method call with |code|, a message for people and, for programs,
// the details {'step': String, 'hresult': int or null}.
void ReplyError(flutter::MethodResult<flutter::EncodableValue>& result,
                const StartError& error, const char* code);

class WebviewBridge {
 public:
  [[nodiscard]] static StartResult<std::unique_ptr<WebviewBridge>> Create(
      flutter::BinaryMessenger* messenger,
      flutter::TextureRegistrar* texture_registrar,
      std::unique_ptr<Webview> webview);
  ~WebviewBridge();

  // Stops handling method calls. The plugin calls this when Dart disposes the
  // webview. The destructor must not do it: an engine that closes detaches its
  // messenger before it destroys its plugins, and using the messenger after
  // that crashes.
  void StopHandlingMethodCalls();

  TextureBridge* texture_bridge() const { return texture_bridge_.get(); }

  int64_t texture_id() const { return texture_id_; }

  // Forwarded from the plugin when a top-level window moves, so WebView2 can
  // re-anchor open dialogs and popups. See Webview::NotifyParentWindowMoved.
  void NotifyParentWindowMoved() { webview_->NotifyParentWindowMoved(); }

 private:
  WebviewBridge(flutter::BinaryMessenger* messenger,
                flutter::TextureRegistrar* texture_registrar,
                std::shared_ptr<TextureBridgeGpu> texture_bridge,
                std::unique_ptr<Webview> webview);

  // Shared with Flutter's raster thread, which may still be drawing the texture
  // when this object is destroyed.
  std::shared_ptr<flutter::TextureVariant> flutter_texture_;
  std::shared_ptr<TextureBridge> texture_bridge_;
  std::unique_ptr<Webview> webview_;
  std::unique_ptr<flutter::EventSink<flutter::EncodableValue>> event_sink_;
  std::unique_ptr<flutter::EventChannel<flutter::EncodableValue>>
      event_channel_;
  std::unique_ptr<flutter::MethodChannel<flutter::EncodableValue>>
      method_channel_;

  flutter::TextureRegistrar* texture_registrar_;
  int64_t texture_id_;

  void HandleMethodCall(
      const flutter::MethodCall<flutter::EncodableValue>& method_call,
      std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result);
  void RegisterEventHandlers();

  template <typename T>
  void EmitEvent(const T& value) {
    if (event_sink_) {
      event_sink_->Success(value);
    }
  }

  void OnPermissionRequested(
      const std::string& url, WebviewPermissionKind permissionKind,
      bool is_user_initiated,
      Webview::WebviewPermissionRequestedCompleter completer);
};
