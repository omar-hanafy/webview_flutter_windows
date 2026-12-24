import 'package:webview_windows/webview_windows.dart';

import 'both_packages.dart';

void main() {
  testBothPackages('this package opens first, webview_windows was prepared', (
    app,
  ) async {
    // What the README recommends for the start of the app.
    await WebviewController.initializeEnvironment();

    final ours = await app.openOurs();
    final theirs = await app.openTheirs();
    await app.expectDrawn(ours);
    await app.expectDrawn(theirs);
    await app.expectTyping(ours, 'ab');
    await app.expectTyping(theirs, 'cd');
  });
}
