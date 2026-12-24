// Two windows, each with its own Flutter engine, as in a multi-window app.
//
// `flutter test` cannot start the second window, because it runs a generated
// library instead of this file. Run these tests on Windows with:
//
//   flutter drive --driver=test_driver/integration_test.dart \
//     --target=integration_test/multi_window_test.dart -d windows
import 'dart:async';
import 'dart:ui' as ui;

import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';

const _runner = MethodChannel('webview_flutter_windows_example/test');

/// Never stops moving, so Flutter is still drawing the webview when it closes.
const _page = '''
<!DOCTYPE html>
<title>Loaded</title>
<style>
  @keyframes move { to { transform: translateX(600px) } }
  div { width: 200px; height: 200px; background: red;
        animation: move .3s infinite alternate }
</style>
<div></div>
''';

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  group('loads a page after a second window closes', () {
    testWidgets(
      'that disposed its webview',
      (tester) => _loadPageAfter(tester, 'closeAfterDispose'),
      timeout: const Timeout(Duration(minutes: 2)),
    );

    testWidgets(
      'with its webview still open',
      (tester) => _loadPageAfter(tester, 'closeWithOpenWebview'),
      timeout: const Timeout(Duration(minutes: 2)),
    );

    testWidgets(
      'while its webview is being created',
      (tester) => _loadPageAfter(tester, 'closeWhileCreating'),
      timeout: const Timeout(Duration(minutes: 2)),
    );
  });
}

Future<void> _loadPageAfter(WidgetTester tester, String secondWindow) async {
  await _finishDrawing(tester);
  // Completes once the second window and its engine are gone.
  await _runner.invokeMethod<void>('openSecondWindow', secondWindow);

  final controller = WebviewController();
  await controller.initialize();
  await tester.pumpWidget(Webview(controller));
  expect(await _loadPage(controller), 'Loaded');
  await tester.pumpWidget(const SizedBox.shrink());
  await controller.dispose();
}

/// Returns once Flutter has drawn everything in this window, which then stays
/// still until the next pump.
///
/// The tests need that before the other window opens or closes. In Flutter 3.50
/// the app can crash when two windows use the graphics card at the same time,
/// with or without a webview: https://github.com/flutter/flutter/issues/197347.
Future<void> _finishDrawing(WidgetTester tester) async {
  await tester.pump();
  // The thread that draws the frames also makes this image, after all of them.
  final recorder = ui.PictureRecorder();
  ui.Canvas(recorder);
  (await recorder.endRecording().toImage(1, 1)).dispose();
}

/// Loads a page and returns its title.
Future<Object?> _loadPage(WebviewController controller) async {
  final loaded = controller.loadingState.firstWhere(
    (state) => state == LoadingState.navigationCompleted,
  );
  await controller.loadStringContent(_page);
  await loaded.timeout(const Duration(seconds: 30));
  return controller.executeScript('document.title');
}

// The entry points of the second window. If one of them fails, its window stays
// open and the test times out.

@pragma('vm:entry-point')
Future<void> closeAfterDispose() async {
  final controller = await _openWebviewInSecondWindow();
  runApp(const SizedBox.shrink());
  await WidgetsBinding.instance.endOfFrame;
  await controller.dispose();
  await _runner.invokeMethod<void>('closeWindow');
}

@pragma('vm:entry-point')
Future<void> closeWithOpenWebview() async {
  await _openWebviewInSecondWindow();
  await _runner.invokeMethod<void>('closeWindow');
}

@pragma('vm:entry-point')
Future<void> closeWhileCreating() async {
  WidgetsFlutterBinding.ensureInitialized();
  unawaited(WebviewController().initialize());
  await _runner.invokeMethod<void>('closeWindow');
}

Future<WebviewController> _openWebviewInSecondWindow() async {
  WidgetsFlutterBinding.ensureInitialized();
  final controller = WebviewController();
  await controller.initialize();
  runApp(Webview(controller));
  if (await _loadPage(controller) != 'Loaded') {
    throw StateError('The page did not load in the second window.');
  }
  // Let some frames through.
  await Future<void>.delayed(const Duration(milliseconds: 150));
  return controller;
}
