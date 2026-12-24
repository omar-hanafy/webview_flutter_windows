import 'dart:io';

import 'package:webview_flutter_windows/webview_flutter_windows.dart';

import 'both_packages.dart';

void main() {
  testBothPackages('webview_windows opens first', (app) async {
    final theirs = await app.openTheirs();
    var ours = await app.openOurs();
    await app.expectDrawn(theirs);
    await app.expectDrawn(ours);

    // The keyboard follows every click.
    await app.expectTyping(ours, 'ab');
    await app.expectTyping(theirs, 'cd');
    await app.expectTyping(ours, 'ef');
    await app.expectTyping(theirs, 'gh');

    // Closing our last webview leaves the other package alone.
    await app.close(ours);
    await app.expectDrawn(theirs);
    await app.expectTyping(theirs, 'ij');

    // Different browser arguments need a data folder of their own.
    await WebviewController.initializeEnvironment(
      userDataPath: Directory.systemTemp.createTempSync().path,
      additionalArguments: '--autoplay-policy=no-user-gesture-required',
    );
    ours = await app.openOurs();
    await app.expectDrawn(theirs);
    await app.expectTyping(ours, 'kl');
  });
}
