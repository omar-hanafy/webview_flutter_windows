// An app that shows a webview of this package next to one of webview_windows.
//
// The example doesn't depend on webview_windows, and version 0.4.0 only builds
// with Visual Studio 2022. So these files are excluded from the analysis, and
// CI adds the package before it runs them:
//
//   flutter pub add webview_windows@0.4.0
//   flutter test integration_test/webview_windows -d windows
//
// Each test file starts the app once, because webview_windows keeps what it set
// up for the UI thread until the app ends.
import 'dart:math' show Point;

import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart' as ours;
import 'package:webview_windows/webview_windows.dart' as theirs;
import 'package:win32/win32.dart';

import '../real_input.dart';

/// Runs [body] in an app that can show a webview of each package.
void testBothPackages(
  String description,
  Future<void> Function(BothPackages app) body,
) {
  final binding = IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  testWidgets(description, (tester) async {
    binding.framePolicy = LiveTestWidgetsFlutterBindingFramePolicy.fullyLive;
    // Lets real clicks reach the widgets. The binding wants it back before the
    // test body ends.
    binding.shouldPropagateDevicePointerEvents = true;
    try {
      final window = await showAppWindow(tester);
      await body(BothPackages(tester, window.view));
    } finally {
      binding.shouldPropagateDevicePointerEvents = false;
    }
  }, timeout: const Timeout(Duration(minutes: 3)));
}

/// A webview of one of the packages. Their controllers have the same methods,
/// but no common type.
class PackageWebview {
  PackageWebview(this.package, this.controller, this.widget);

  final String package;
  final dynamic controller;
  final Widget widget;
  String typed = '';
}

/// The app: every open webview side by side.
class BothPackages {
  BothPackages(this._tester, this._view);

  static const _page = '''
<!DOCTYPE html>
<title>Loaded</title>
<script>
  var typed = '';
  onkeydown = (event) => typed += event.key;
</script>
''';

  final WidgetTester _tester;
  final HWND _view;
  final List<PackageWebview> _open = [];
  int _nextColor = 0;

  Future<PackageWebview> openOurs() {
    final controller = ours.WebviewController();
    return _show(
      PackageWebview(
        'webview_flutter_windows',
        controller,
        ours.Webview(controller),
      ),
    );
  }

  Future<PackageWebview> openTheirs() {
    final controller = theirs.WebviewController();
    return _show(
      PackageWebview('webview_windows', controller, theirs.Webview(controller)),
    );
  }

  Future<PackageWebview> _show(PackageWebview webview) async {
    await webview.controller.initialize();
    _open.add(webview);
    await _layOut();
    await webview.controller.loadStringContent(_page);
    Object? title;
    await waitUntil(
      _tester,
      () async => (title = await _run(webview, 'document.title')) == 'Loaded',
      timeout: const Duration(seconds: 30),
      reason: '${webview.package} to load its page',
      seen: () => 'the title is "$title"',
    );
    await expectDrawn(webview);
    return webview;
  }

  Future<void> close(PackageWebview webview) async {
    _open.remove(webview);
    await _layOut();
    await webview.controller.dispose();
  }

  /// Gives the page a new color and waits until the screen shows it. A blank
  /// webview also loads pages and runs scripts, so only the screen tells
  /// whether it works.
  Future<void> expectDrawn(PackageWebview webview) async {
    const colors = [0xff0000, 0x0000ff, 0xffff00, 0xff00ff, 0x00ffff];
    final color = colors[_nextColor++ % colors.length];
    await _run(webview, "document.body.style.background = '${_css(color)}'");
    var screen = 0;
    await waitUntil(
      _tester,
      () async => _near(screen = screenColor(_center(webview)), color),
      reason: '${webview.package} to show ${_css(color)}',
      seen: () => 'the screen shows ${_css(screen)}',
    );
  }

  /// Clicks into the page and types [text] with the keyboard.
  Future<void> expectTyping(PackageWebview webview, String text) async {
    clickAt(_center(webview));
    await waitUntil(
      _tester,
      () async => await _run(webview, 'document.hasFocus()') == true,
      reason: 'the click to focus the page of ${webview.package}',
    );
    typeText(text);
    webview.typed += text;
    Object? typed;
    await waitUntil(
      _tester,
      () async => (typed = await _run(webview, 'typed')) == webview.typed,
      reason: '"${webview.typed}" to arrive in the page of ${webview.package}',
      seen: () => 'the page got "$typed"',
    );
  }

  Future<Object?> _run(PackageWebview webview, String script) async =>
      await webview.controller.executeScript(script);

  Future<void> _layOut() => _tester.pumpWidget(
    Directionality(
      textDirection: TextDirection.ltr,
      child: Row(
        children: [
          for (final webview in _open)
            Expanded(key: ValueKey(webview), child: webview.widget),
        ],
      ),
    ),
  );

  Point<int> _center(PackageWebview webview) =>
      screenPoint(_tester, find.byKey(ValueKey(webview)), _view);

  static String _css(int color) =>
      '#${color.toRadixString(16).padLeft(6, '0')}';

  /// Whether two colors look the same. The way to the screen can round them.
  static bool _near(int a, int b) => [
    16,
    8,
    0,
  ].every((shift) => ((a >> shift & 0xff) - (b >> shift & 0xff)).abs() < 24);
}
