// Real-input integration test for the window focus fix
// (https://github.com/jnschulze/flutter-webview-windows/issues/230).
//
// Unlike regular widget tests, this test injects REAL Win32 input through
// SendInput and asserts on REAL window manager state (foreground window,
// focused HWND). It verifies that:
//
//  1. Clicking inside the webview does NOT deactivate the Flutter window.
//  2. Keyboard input reaches the web page after clicking it.
//  3. Clicking back on Flutter UI returns Win32 focus to the Flutter view
//     immediately (no second click / window re-activation needed).
//  4. Typing then reaches Flutter widgets again, and the whole cycle can
//     repeat.
//
// A second test reopens a Scaffold drawer next to a live webview, which made
// the focus coordinator query an unmounted context (issue #15).
//
// Run with: flutter test integration_test/focus_test.dart -d windows

import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';
import 'package:win32/win32.dart';

import 'real_input.dart';

const String _testPageHtml = '''
<!DOCTYPE html>
<html>
  <body style="margin:0;background:#ffffff">
    <input id="i" autocomplete="off"
           style="position:absolute;inset:0;width:100%;height:100%;font-size:32px;border:none;outline:none" />
  </body>
</html>
''';

void main() {
  final binding = IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  testWidgets(
    'webview click keeps window active and keyboard focus round-trips',
    (tester) async {
      binding.framePolicy = LiveTestWidgetsFlutterBindingFramePolicy.fullyLive;
      // Without this, the live test binding swallows real device pointer
      // events instead of dispatching them to the widget tree. The binding
      // verifies the flag is restored at the END OF THE TEST BODY (before
      // tearDown callbacks run), so it must be reset in a finally block.
      binding.shouldPropagateDevicePointerEvents = true;

      final webviewController = WebviewController();
      try {
        await webviewController.initialize();

        final navigationCompleted = webviewController.loadingState.firstWhere(
          (state) => state == LoadingState.navigationCompleted,
        );

        final textController = TextEditingController();
        const textFieldKey = Key('flutter-text-field');

        await tester.pumpWidget(
          MaterialApp(
            home: Scaffold(
              body: Column(
                children: [
                  Padding(
                    padding: const EdgeInsets.all(16),
                    child: TextField(
                      key: textFieldKey,
                      controller: textController,
                      decoration: const InputDecoration(
                        border: OutlineInputBorder(),
                        labelText: 'Flutter text field',
                      ),
                    ),
                  ),
                  Expanded(child: Webview(webviewController)),
                ],
              ),
            ),
          ),
        );
        await tester.pump();

        final (top: topHwnd, view: viewHwnd) = await showAppWindow(tester);

        // Load the test page and wait until it is ready.
        await webviewController.loadStringContent(_testPageHtml);
        await navigationCompleted.timeout(const Duration(seconds: 30));
        await delay(1500);
        await tester.pump();

        final webviewCenter = screenPoint(
          tester,
          find.byType(Webview),
          viewHwnd,
        );
        final textFieldCenter = screenPoint(
          tester,
          find.byKey(textFieldKey),
          viewHwnd,
        );

        // ----------------------------------------------------------------
        // 1. Click inside the webview.
        // ----------------------------------------------------------------
        clickAt(webviewCenter);
        await waitUntil(
          tester,
          () async => webviewController.hasNativeFocus,
          reason:
              'webview should hold native focus after being clicked '
              '(focus event from WebView2)',
        );

        // The original #230 symptom: the whole window lost activation here.
        expect(
          GetForegroundWindow(),
          equals(topHwnd),
          reason:
              'clicking the webview must not deactivate the host window '
              '(jnschulze/flutter-webview-windows#230)',
        );

        final webviewFocusHwnd = globalFocusHwnd();
        expect(
          webviewFocusHwnd,
          isNot(equals(viewHwnd)),
          reason: 'WebView2 should hold real Win32 focus while typing',
        );
        expect(
          IsChild(viewHwnd, webviewFocusHwnd),
          isTrue,
          reason:
              'the WebView2 input window must live inside the Flutter '
              'view window tree (reparenting fix)',
        );

        // ----------------------------------------------------------------
        // 2. Real typing reaches the web page.
        // ----------------------------------------------------------------
        typeText('ab');
        await waitUntil(
          tester,
          () async => await _webInputValue(webviewController) == 'ab',
          reason: 'keystrokes should reach the web page input',
        );

        // ----------------------------------------------------------------
        // 3. Click the Flutter text field; focus must return immediately.
        // ----------------------------------------------------------------
        clickAt(textFieldCenter);
        await waitUntil(
          tester,
          () async => globalFocusHwnd() == viewHwnd,
          reason:
              'Win32 focus should return to the Flutter view as soon as '
              'Flutter UI is clicked (no second click required)',
        );
        expect(
          GetForegroundWindow(),
          equals(topHwnd),
          reason: 'window must stay active during the focus handover',
        );

        typeText('cd');
        await waitUntil(
          tester,
          () async => textController.text.contains('cd'),
          reason: 'typing after clicking Flutter UI must reach the TextField',
        );

        // ----------------------------------------------------------------
        // 4. Round trip: back into the webview.
        // ----------------------------------------------------------------
        clickAt(webviewCenter);
        await waitUntil(
          tester,
          () async => webviewController.hasNativeFocus,
          reason: 'webview should be focusable again after the round trip',
        );
        typeText('ef');
        await waitUntil(tester, () async {
          final value = await _webInputValue(webviewController);
          return value is String && value.contains('ef');
        }, reason: 'keystrokes should reach the web page input again');
        expect(GetForegroundWindow(), equals(topHwnd));

        // Tear down cleanly.
        await tester.pumpWidget(const SizedBox());
        await tester.pump();
        await webviewController.dispose();
      } finally {
        binding.shouldPropagateDevicePointerEvents = false;
      }
    },
    timeout: const Timeout(Duration(minutes: 5)),
  );

  testWidgets('reopening a Scaffold drawer with a live webview reports no '
      'errors', (tester) async {
    final webviewController = WebviewController();
    await webviewController.initialize();

    await tester.pumpWidget(
      MaterialApp(
        home: Scaffold(
          appBar: AppBar(title: const Text('Drawer')),
          drawer: const NavigationDrawer(children: []),
          body: Webview(webviewController),
        ),
      ),
    );
    await tester.pumpAndSettle();

    // Every open after the first re-focuses the drawer's FocusScopeNode
    // before its FocusScope is rebuilt.
    for (var open = 1; open <= 3; open++) {
      await tester.tap(find.byTooltip('Open navigation menu'));
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull, reason: 'drawer open #$open');

      tester.state<ScaffoldState>(find.byType(Scaffold)).closeDrawer();
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull, reason: 'drawer close #$open');
    }

    await tester.pumpWidget(const SizedBox());
    await tester.pump();
    await webviewController.dispose();
  }, timeout: const Timeout(Duration(minutes: 2)));
}

Future<dynamic> _webInputValue(WebviewController controller) {
  return controller.executeScript("document.getElementById('i').value");
}
