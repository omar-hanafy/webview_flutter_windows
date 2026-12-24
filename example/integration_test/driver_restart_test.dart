// Restarts the graphics driver while a webview is open, as an update of the
// driver does.
//
// The start failure tests only simulate that. Their device knows at once that
// it was removed, but a real one doesn't until a call reaches its driver.
//
// The screen goes dark for a moment, and Flutter can't draw in this app
// afterwards (flutter/flutter#198615). So the test has an app of its own, needs
// administrator rights, and only runs with:
//
//   flutter test integration_test/driver_restart_test.dart -d windows --dart-define=RESTART_GRAPHICS_DRIVER=true
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';

import 'webview_page.dart';

const _enabled = bool.fromEnvironment('RESTART_GRAPHICS_DRIVER');
const _size = Size(640, 480);

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized().defaultTestTimeout =
      const Timeout(Duration(minutes: 2));

  testWidgets('the graphics driver restarts while a webview is open', (
    tester,
  ) async {
    final page = WebviewPage(tester);
    await page.open();
    await _restartGraphicsDriver();

    // Windows can say it a moment later.
    Object? error;
    await waitUntil(() async {
      try {
        await page.controller.setSize(_size);
      } on PlatformException catch (e) {
        error = e;
      }
      return error != null;
    }, () => 'The open webview did not notice that its device is gone.');
    expect(error, _deviceRemoved);
    await expectLater(page.controller.resume(), throwsA(_deviceRemoved));
    // The widget reports it by itself if the restart changed its size.
    expect(tester.takeException(), anyOf(isNull, _deviceRemoved));

    // The next webview gets a new device.
    final next = WebviewController();
    await next.initialize();
    await next.setSize(_size);

    await next.dispose();
    await page.controller.dispose();
  }, skip: !_enabled);
}

Future<void> _restartGraphicsDriver() async {
  final restart = await Process.run('powershell', [
    '-NoProfile',
    '-Command',
    r'$displays = @(Get-PnpDevice -Class Display -PresentOnly -Status OK); '
        r'if (!$displays) { throw "There is no display adapter." }; '
        r'foreach ($display in $displays) { '
        r'pnputil /restart-device $display.InstanceId; '
        r'if ($LASTEXITCODE) { exit $LASTEXITCODE } }',
  ]);
  expect(restart.exitCode, 0, reason: '${restart.stdout}${restart.stderr}');
}

final _deviceRemoved = isA<PlatformException>()
    .having((e) => e.code, 'code', 'method_failed')
    .having((e) => e.details, 'details', {
      'step': 'capture',
      'hresult': 0x887A0005, // DXGI_ERROR_DEVICE_REMOVED
    });
