// Two windows, each with its own Flutter engine, as in a multi-window app.
//
// `flutter test` cannot start the second window, because it runs a generated
// library instead of this file. Run these tests on Windows with:
//
//   flutter drive --driver=test_driver/integration_test.dart \
//     --target=integration_test/multi_window_test.dart -d windows
import 'dart:async';
import 'dart:isolate';
import 'dart:ui' as ui;

import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';

import 'webview_page.dart';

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
  IntegrationTestWidgetsFlutterBinding.ensureInitialized().defaultTestTimeout =
      const Timeout(Duration(minutes: 2));

  tearDown(letPluginStartOver);

  group('loads a page after a second window closes', () {
    testWidgets(
      'that disposed its webview',
      (tester) => _loadPageAfter(tester, 'closeAfterDispose'),
    );

    testWidgets(
      'with its webview still open',
      (tester) => _loadPageAfter(tester, 'closeWithOpenWebview'),
    );

    testWidgets(
      'while its webview is being created',
      (tester) => _loadPageAfter(tester, 'closeWhileCreating'),
    );
  });

  // All windows share a thread, which has one dispatcher queue. The engine that
  // creates the first webview also creates the queue.
  group('after the window that created the dispatcher queue closed', () {
    testWidgets('an open webview keeps painting', (tester) async {
      final second = await _SecondWindow.open(tester);
      final page = WebviewPage(tester);
      await page.open();
      await second.close();
      await page.expectRepaints();
      await page.close();
    });

    testWidgets('the next webview starts', (tester) async {
      final second = await _SecondWindow.open(tester);
      final first = WebviewPage(tester);
      await first.open();
      await second.close();
      await first.close();

      final next = WebviewPage(tester);
      await next.open();
      await next.close();
    });

    testWidgets('a webview starts although its environment failed before', (
      tester,
    ) async {
      final second = await _SecondWindow.open(tester);
      await letPluginStartOver();
      await second.close();

      final page = WebviewPage(tester);
      await page.open();
      await page.close();
    });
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

/// A second window that creates the dispatcher queue. It never draws anything.
class _SecondWindow {
  _SecondWindow._(this._tester, this._commands, this._closed);

  static const _port = 'webview_flutter_windows_example/second_window';

  final WidgetTester _tester;
  final SendPort _commands;
  final Future<void> _closed;

  static Future<_SecondWindow> open(WidgetTester tester) async {
    await waitUntil(
      () async => !await hasDispatcherQueue(),
      () => 'The first window already has a dispatcher queue.',
    );
    await _finishDrawing(tester);
    final messages = ReceivePort();
    ui.IsolateNameServer.removePortNameMapping(_port);
    ui.IsolateNameServer.registerPortWithName(messages.sendPort, _port);
    final closed = _runner.invokeMethod<void>(
      'openSecondWindow',
      'createWebviewAndWait',
    );
    final commands = await messages.first.timeout(const Duration(minutes: 1));
    return _SecondWindow._(tester, commands as SendPort, closed);
  }

  /// Completes once the window and its engine are gone.
  Future<void> close() async {
    await _finishDrawing(_tester);
    _commands.send(null);
    await _closed.timeout(const Duration(seconds: 30));
  }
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

@pragma('vm:entry-point')
Future<void> createWebviewAndWait() async {
  WidgetsFlutterBinding.ensureInitialized();
  await WebviewController().initialize();
  final commands = ReceivePort();
  ui.IsolateNameServer.lookupPortByName(
    _SecondWindow._port,
  )!.send(commands.sendPort);
  await commands.first;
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
