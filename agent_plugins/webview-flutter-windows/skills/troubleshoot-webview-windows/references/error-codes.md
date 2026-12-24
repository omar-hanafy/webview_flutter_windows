# Native error codes and channel contract

`PlatformException.code` values raised by the native side, verbatim from the
plugin sources.

The channel names below apply from 1.4.0 on. Older versions use
`io.jns.webview.win` in place of `webview_flutter_windows`.

## Plugin channel (`webview_flutter_windows`)

| Code | Raised by | Meaning |
| --- | --- | --- |
| `environment_creation_failed` | `initialize`, `initializeEnvironment` | WebView2 environment could not be created: runtime missing, or user data folder locked/unwritable. |
| `environment_already_initialized` | `initializeEnvironment` | Called while at least one controller is alive. The environment is reference counted; dispose all controllers first. |
| `webview_creation_failed` | `initialize` | Environment exists but the webview/controller could not be created. `0x8007139F` in the message (`-0x7ff8ec61` before 1.4.0): another environment uses the same user data folder with different options, for example `webview_windows` in the same app. |
| `invalid_arguments` | `initializeEnvironment`, `dispose` | Malformed method-channel arguments (usually an app/package version mismatch). |
| `invalid_id` | `dispose` | Unknown texture id. |
| `unsupported_platform` | `initialize`, `initializeEnvironment` | The Windows Runtime, UI thread dispatcher queue, graphics capture, or Direct3D device is unavailable. |

## Per-instance channel (`webview_flutter_windows/<textureId>`)

| Code | Raised by | Meaning |
| --- | --- | --- |
| `invalidArguments` | any instance method | Argument had the wrong type/shape (note the camelCase spelling on this channel). |
| `script_failed` | `executeScript`, `addScriptToExecuteOnDocumentCreated` | The script failed to execute. |
| `not_supported` | `postWebMessage`, virtual host mapping, others | The underlying WebView2 call rejected the operation (e.g. message was not valid JSON). |
| `method_failed` | settings methods (`setDefaultContextMenusEnabled`, suspend/resume, etc.) | The native call returned a failure HRESULT. |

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
