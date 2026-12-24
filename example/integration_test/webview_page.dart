// What the integration tests share: a webview whose pixels they can read, and
// a plugin that starts from nothing.
import 'dart:ui' as ui;

import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';

/// A webview that fills the window and shows a page of one colour.
class WebviewPage {
  /// Shows [controller], or a new one.
  WebviewPage(this._tester, [WebviewController? controller])
    : controller = controller ?? WebviewController();

  final WidgetTester _tester;
  final WebviewController controller;
  final _boundary = GlobalKey();

  static const _red = 0xFF0000;
  static const _green = 0x00FF00;

  /// Starts the webview if necessary, and waits until Flutter draws its page.
  Future<void> open() async {
    await controller.initialize();
    await _tester.pumpWidget(
      RepaintBoundary(key: _boundary, child: Webview(controller)),
    );
    final loaded = controller.loadingState.firstWhere(
      (state) => state == LoadingState.navigationCompleted,
    );
    await controller.loadStringContent(
      '<body style="background: ${_css(_red)}"></body>',
    );
    await loaded.timeout(const Duration(seconds: 30));
    await _expectColour(_red);
  }

  /// Changes the page and waits until Flutter draws the change.
  Future<void> expectRepaints() async {
    await controller.executeScript(
      'document.body.style.background = "${_css(_green)}"',
    );
    await _expectColour(_green);
  }

  Future<void> close() async {
    await _tester.pumpWidget(const SizedBox.shrink());
    await controller.dispose();
  }

  /// Looks at the pixels, because scripts also run in a webview that nobody
  /// can see.
  Future<void> _expectColour(int rgb) async {
    var pixel = -1;
    await waitUntil(() async {
      await _tester.pump();
      return (pixel = await _centrePixel()) == rgb;
    }, () => 'Flutter draws ${_css(pixel)} for the webview, not ${_css(rgb)}.');
  }

  Future<int> _centrePixel() async {
    final boundary =
        _boundary.currentContext!.findRenderObject()! as RenderRepaintBoundary;
    final image = await boundary.toImage();
    final data = (await image.toByteData(format: ui.ImageByteFormat.rawRgba))!;
    final centre = 4 * (image.width * (image.height ~/ 2) + image.width ~/ 2);
    image.dispose();
    return data.getUint32(centre) >> 8;
  }

  static String _css(int rgb) => '#${rgb.toRadixString(16).padLeft(6, '0')}';
}

/// Makes the plugin forget what it keeps between two webviews. It does that
/// after every start that fails.
Future<void> letPluginStartOver() => expectLater(
  WebviewController.initializeEnvironment(browserExePath: r'C:\missing'),
  throwsA(
    isA<PlatformException>().having(
      (e) => e.code,
      'code',
      'environment_creation_failed',
    ),
  ),
);

/// Whether the thread of the windows has a dispatcher queue. Webviews need one,
/// and the plugin only creates it if there is none.
Future<bool> hasDispatcherQueue() async => (await const MethodChannel(
  'webview_flutter_windows_example/test',
).invokeMethod<bool>('hasDispatcherQueue'))!;

/// Fails with [reason] unless [condition] becomes true within 20 seconds.
Future<void> waitUntil(
  Future<bool> Function() condition,
  String Function() reason,
) async {
  final watch = Stopwatch()..start();
  while (!await condition()) {
    if (watch.elapsed > const Duration(seconds: 20)) {
      fail(reason());
    }
    await Future<void>.delayed(const Duration(milliseconds: 20));
  }
}
