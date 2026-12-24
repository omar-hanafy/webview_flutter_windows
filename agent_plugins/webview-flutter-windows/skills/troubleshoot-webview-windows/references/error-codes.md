# Native error codes and channel contract

`PlatformException.code` values raised by the native side, verbatim from the
plugin sources.

The channel names below apply from 1.4.0 on. Older versions use
`io.jns.webview.win` in place of `webview_flutter_windows`.

## Plugin channel (`webview_flutter_windows`)

| Code | Raised by | Meaning |
| --- | --- | --- |
| `environment_creation_failed` | `initialize`, `initializeEnvironment` | WebView2 environment could not be created: runtime missing, wrong `browserExePath`, or a multithreaded main thread. |
| `environment_already_initialized` | `initializeEnvironment` | Called while at least one controller is alive. The environment is reference counted; dispose all controllers first. |
| `webview_creation_failed` | `initialize` | Environment exists but the webview/controller could not be created, for example because the user data folder is locked/unwritable. |
| `invalid_arguments` | `initializeEnvironment`, `dispose` | Malformed method-channel arguments (usually an app/package version mismatch). |
| `invalid_id` | `dispose` | Unknown texture id. |
| `unsupported_platform` | `initialize`, `initializeEnvironment` | The Windows Runtime, UI thread dispatcher queue, graphics capture, or Direct3D device is unavailable. |

## Why a webview did not start (package `>=1.4.0`)

`unsupported_platform`, `environment_creation_failed` and
`webview_creation_failed` name the failed step and the Windows error:

- `details` is `{'step': String, 'hresult': int?}`. `hresult` is unsigned
  (`0x887A0004`), and null if Windows answered "not supported" without an
  error. Both are stable.
- `message` is for people and may change:
  `Creating the Direct3D 11 device failed (D3D11CreateDevice: HRESULT 0x887A0004).`
- The plugin prints the same message to the console, if the app has one.
- Nothing of a failed attempt is kept. The next `initialize()` starts from the
  beginning, so offering "try again" is worthwhile.

| `code` | `details['step']` | `message` starts with |
| --- | --- | --- |
| `unsupported_platform` | `windowsRuntime` | Initializing the Windows Runtime failed |
| `unsupported_platform` | `graphicsCapture` | Windows::Graphics::Capture::GraphicsCaptureSession is not supported |
| `unsupported_platform` | `direct3d11` | Creating the Direct3D 11 device failed |
| `unsupported_platform` | `dispatcherQueue` | Initializing the UI thread dispatcher queue failed |
| `unsupported_platform` | `compositor` | Creating the compositor failed |
| `environment_creation_failed` | `environment` | Creating the WebView2 environment failed |
| `webview_creation_failed` | `messageWindow` | Creating the message window failed |
| `webview_creation_failed` | `controller` | Creating the WebView2 controller failed |
| `webview_creation_failed` | `surface` | Connecting the webview to its surface failed |
| `webview_creation_failed` | `capture` | Capturing the webview failed |

| `hresult` | `step` | Cause and fix |
| --- | --- | --- |
| `0x80070002` | `environment` | WebView2 Runtime not installed, or `browserExePath` does not exist. |
| `0x80010106` | `environment` | The runner's main thread is multithreaded. `windows/runner/main.cpp` must call `CoInitializeEx` with `COINIT_APARTMENTTHREADED`. |
| `0x80080005` | `controller` | WebView2 cannot use the user data folder: missing drive, not writable, or a file has that name. |
| `0x8007139F` | `controller` | Something else uses the same user data folder with other options, for example `webview_windows` in the same app. Before 1.4.0 the message shows it as `-0x7ff8ec61`. |
| `0x887A0005` | `capture` | The graphics device was removed (driver update or crash). Dispose the controller and create a new one. If Flutter's whole window stays blank or frozen, restart the app ([flutter/flutter#198615](https://github.com/flutter/flutter/issues/198615)). If a page is changing when the device is removed, an error inside Windows can end the app. |

Up to 1.3.3 the first two codes had only the message "The platform is not
supported" or none, `details` was null, and `unsupported_platform` stayed until
the app restarted.

## Per-instance channel (`webview_flutter_windows/<textureId>`)

| Code | Raised by | Meaning |
| --- | --- | --- |
| `invalidArguments` | any instance method | Argument had the wrong type/shape (note the camelCase spelling on this channel). |
| `script_failed` | `executeScript`, `addScriptToExecuteOnDocumentCreated` | The script failed to execute. |
| `not_supported` | `postWebMessage`, virtual host mapping, others | The underlying WebView2 call rejected the operation (e.g. message was not valid JSON). |
| `method_failed` | settings methods (`setDefaultContextMenusEnabled`, suspend/resume, etc.) | The native call returned a failure HRESULT. |
| `method_failed` with `details` | `setSize`, `resume` (package `>=1.4.0`) | The page cannot be shown. `details` as above, with the step `capture`. The `Webview` widget reports it to `FlutterError.onError`. |

## Dart-side errors (not PlatformException)

| Error | Meaning |
| --- | --- |
| `StateError: WebviewController is not initialized. Call initialize() first.` | Instance method before `initialize()` completed. |
| `StateError: WebviewController.initialize() called after dispose.` | Lifecycle bug; create a new controller. |
| `MissingPluginException` | No native side: non-Windows host, or a test without channel mocks. |
| Error event on `webMessage` | Page posted something that is not valid JSON. |

## Channel and event contract (for debugging with logs)

- Plugin channel: `webview_flutter_windows`
  (methods: `initialize`, `dispose`, `initializeEnvironment`,
  `getWebViewVersion`, `reclaimFocus`).
- `initialize` returns `{'textureId': <int>}`; the per-instance method
  channel is `webview_flutter_windows/<textureId>` and the event channel is
  `webview_flutter_windows/<textureId>/events`.
- Event payloads are maps `{'type': <String>, 'value': <dynamic>}` with
  types: `urlChanged`, `loadingStateChanged`, `onLoadError`,
  `historyChanged`, `securityStateChanged`, `titleChanged`, `cursorChanged`,
  `webMessageReceived`, `containsFullScreenElementChanged`,
  `downloadEvent`, `focus`.
- Enum values cross the channel as integer indexes; their order is a wire
  contract shared with the C++ side.
