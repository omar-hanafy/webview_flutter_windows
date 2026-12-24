# webview_flutter_windows_example

Demonstrates how to use the webview_flutter_windows plugin: a minimal browser with a
URL bar, loading indicator, DevTools access, permission prompts, and
suspend/resume.

Run it with:

```sh
flutter run -d windows
```

The real-input integration test for the keyboard-focus behavior lives in
[`integration_test/focus_test.dart`](integration_test/focus_test.dart) and
requires an interactive Windows session:

```sh
flutter test integration_test/focus_test.dart -d windows
```

[`integration_test/multi_window_test.dart`](integration_test/multi_window_test.dart)
covers apps with several windows, each with its own Flutter engine. It needs
`flutter drive`:

```sh
flutter drive --driver=test_driver/integration_test.dart --target=integration_test/multi_window_test.dart -d windows
```

[`integration_test/driver_restart_test.dart`](integration_test/driver_restart_test.dart)
restarts the graphics driver while a webview is open. The screen goes dark for a
moment, and it needs a terminal with administrator rights:

```sh
flutter test integration_test/driver_restart_test.dart -d windows --dart-define=RESTART_GRAPHICS_DRIVER=true
```

The tests in [`integration_test/webview_windows/`](integration_test/webview_windows)
open webviews of this package and of `webview_windows` in one app. The example
doesn't depend on `webview_windows`, so add it before you run them. Version
0.4.0 only builds with Visual Studio 2022:

```sh
flutter pub add webview_windows@0.4.0
flutter test integration_test/webview_windows -d windows
```
