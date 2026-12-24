import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:webview_windows/webview_windows.dart';

import 'both_packages.dart';

void main() {
  testBothPackages('this package opens first', (app) async {
    final ours = await app.openOurs();

    // A limit of webview_windows, which the README explains. It creates the
    // dispatcher queue of the UI thread itself and fails if there is one.
    await expectLater(
      WebviewController().initialize(),
      throwsA(
        isA<PlatformException>().having(
          (e) => e.code,
          'code',
          'unsupported_platform',
        ),
      ),
    );

    await app.expectDrawn(ours);
    await app.expectTyping(ours, 'ab');
  });
}
