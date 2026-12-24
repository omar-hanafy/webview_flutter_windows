// Takes away one thing that a webview needs to start. The app has to learn what
// it was, and the next webview has to start and paint once it is back.
//
// The app's runner does that (windows/runner/start_faults.cpp), not the plugin.
// Run these tests on Windows with:
//
//   flutter test integration_test/start_failure_test.dart -d windows
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';

import 'webview_page.dart';

const _runner = MethodChannel('webview_flutter_windows_example/test');

const _unsupported = 0x887A0004; // DXGI_ERROR_UNSUPPORTED
const _deviceRemoved = 0x887A0005; // DXGI_ERROR_DEVICE_REMOVED

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized().defaultTestTimeout =
      const Timeout(Duration(minutes: 2));

  late final bool anotherPluginHasAQueue;
  setUpAll(() async => anotherPluginHasAQueue = await hasDispatcherQueue());

  tearDown(() async {
    await _runner.invokeMethod<void>('repairDirect3D');
    await letPluginStartOver();
  });

  testWidgets('says why Direct3D failed', (tester) async {
    await _runner.invokeMethod<void>('failDirect3D', _unsupported);
    await expectLater(
      WebviewController().initialize(),
      throwsA(
        _isStartError(
          code: 'unsupported_platform',
          message:
              'Creating the Direct3D 11 device failed '
              '(D3D11CreateDevice: HRESULT 0x887A0004).',
          step: 'direct3d11',
          hresult: _unsupported,
        ),
      ),
    );
  });

  testWidgets('starts once Direct3D works again', (tester) async {
    final page = WebviewPage(tester);
    await _runner.invokeMethod<void>('failDirect3D', _unsupported);
    await expectLater(
      page.controller.initialize(),
      throwsA(isA<PlatformException>()),
    );

    await _runner.invokeMethod<void>('repairDirect3D');
    await page.open();
    await page.close();
  });

  testWidgets('paints without a hardware device', (tester) async {
    if ((await _runner.invokeMethod<bool>('hasGraphicsCard'))!) {
      markTestSkipped(
        'Flutter draws on the graphics card of this computer, which cannot '
        'show what a software device paints.',
      );
      return;
    }
    await _runner.invokeMethod<void>('failHardwareDirect3D', _unsupported);
    await _expectStarts(tester);
  });

  testWidgets('says why the environment failed, then starts', (tester) async {
    await expectLater(
      WebviewController.initializeEnvironment(browserExePath: r'C:\missing'),
      throwsA(
        _isStartError(
          code: 'environment_creation_failed',
          message:
              'Creating the WebView2 environment failed '
              '(CreateCoreWebView2EnvironmentWithOptions: HRESULT 0x80070002).',
          step: 'environment',
          hresult: 0x80070002, // ERROR_FILE_NOT_FOUND
        ),
      ),
    );

    await _expectStarts(tester);
  });

  group('starts after the graphics device was removed', () {
    testWidgets('with no webview open', (tester) async {
      await _runner.invokeMethod<void>('useRemovableDevice');
      final first = WebviewController();
      await first.initialize();
      await first.dispose();
      await _runner.invokeMethod<void>('removeDevice');

      await _expectStarts(tester);
    });

    testWidgets('with a webview open, which says why it stays blank', (
      tester,
    ) async {
      await _runner.invokeMethod<void>('useRemovableDevice');
      final first = WebviewController();
      await first.initialize();
      await _runner.invokeMethod<void>('removeDevice');
      await expectLater(first.resume(), throwsA(_captureFailed));

      await _expectStarts(tester);
      await first.dispose();
    });

    testWidgets('with a webview running, which says why it stopped', (
      tester,
    ) async {
      final first = await _openStillPage();
      await _runner.invokeMethod<void>('removeDevice');
      await expectLater(first.setSize(_size), throwsA(_captureFailed));
      await expectLater(first.resume(), throwsA(_captureFailed));

      await _expectStarts(tester);
      await first.dispose();
    });

    testWidgets('with a webview running that nobody has shown yet', (
      tester,
    ) async {
      final first = await _openStillPage();
      await _runner.invokeMethod<void>('removeDevice');

      // Now Flutter asks for the first picture.
      await tester.pumpWidget(Webview(first));
      Object? reported;
      await waitUntil(() async {
        await tester.pump();
        return (reported ??= tester.takeException()) != null;
      }, () => 'The widget did not report that its webview stays blank.');
      expect(reported, _captureFailed);

      await _expectStarts(tester);
      await first.dispose();
    });

    testWidgets('while a webview is being created', (tester) async {
      await _runner.invokeMethod<void>('useRemovableDevice');
      final first = WebviewController();
      final firstStarts = first.initialize();
      await _runner.invokeMethod<void>('removeDevice');
      expect(first.value.isInitialized, isFalse);

      await _expectStarts(tester);
      await firstStarts;
      await first.dispose();
    });
  });

  testWidgets('starts after the owner of the dispatcher queue shut it down', (
    tester,
  ) async {
    if (anotherPluginHasAQueue) {
      markTestSkipped('The queue belongs to another plugin of this app.');
      return;
    }
    await waitUntil(
      () async => !await hasDispatcherQueue(),
      () => 'The plugin still has a dispatcher queue after a failed start.',
    );
    await _runner.invokeMethod<void>('createDispatcherQueue');
    await _expectStarts(tester);
    await _runner.invokeMethod<void>('shutDownDispatcherQueue');
    await waitUntil(
      () async =>
          (await _runner.invokeMethod<bool>('dispatcherQueueIsShutDown'))!,
      () => 'The dispatcher queue did not shut down.',
    );

    await _expectStarts(tester);
  });
}

const _size = Size(640, 480);

/// A webview on a device that can be removed, once its page no longer changes.
/// If the device goes away right after a frame, a thread of Windows' own
/// capture (GraphicsCapture.dll) can end the app with an error that nobody can
/// catch.
Future<WebviewController> _openStillPage() async {
  await _runner.invokeMethod<void>('useRemovableDevice');
  final controller = WebviewController();
  await controller.initialize();
  await controller.setSize(_size);
  final loaded = controller.loadingState.firstWhere(
    (state) => state == LoadingState.navigationCompleted,
  );
  await controller.loadStringContent('<body style="background: red"></body>');
  await loaded.timeout(const Duration(seconds: 30));
  await Future<void>.delayed(const Duration(seconds: 2));
  return controller;
}

/// A new webview starts and paints.
Future<void> _expectStarts(WidgetTester tester) async {
  final page = WebviewPage(tester);
  await page.open();
  await page.close();
}

final _captureFailed = _isStartError(
  code: 'method_failed',
  message:
      'Capturing the webview failed '
      '(Direct3D11CaptureFramePool::Create: HRESULT 0x887A0005).',
  step: 'capture',
  hresult: _deviceRemoved,
);

Matcher _isStartError({
  required String code,
  required String message,
  required String step,
  required int hresult,
}) => isA<PlatformException>()
    .having((e) => e.code, 'code', code)
    .having((e) => e.message, 'message', message)
    .having((e) => e.details, 'details', {'step': step, 'hresult': hresult});
