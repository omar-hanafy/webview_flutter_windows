// Real Win32 input and real screen pixels for integration tests.
//
// Regular widget tests send events to the widget tree. These helpers go through
// Windows instead, so a test sees what a user sees: which window gets the
// keyboard, and whether the page is really on the screen.
import 'dart:ffi';
import 'dart:math' as math;

import 'package:ffi/ffi.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:win32/win32.dart';

/// Brings the app window to the front at a fixed place, above all others.
Future<({HWND top, HWND view})> showAppWindow(WidgetTester tester) async {
  final runnerClassName = 'FLUTTER_RUNNER_WIN32_WINDOW'.toPcwstr();
  final viewClassName = 'FLUTTERVIEW'.toPcwstr();
  final top = FindWindow(runnerClassName, null).value;
  expect(
    top.address,
    isNot(equals(0)),
    reason: 'top-level Flutter runner window not found',
  );
  final view = FindWindowEx(top, null, viewClassName, null).value;
  expect(
    view.address,
    isNot(equals(0)),
    reason: 'FLUTTERVIEW child window not found',
  );
  free(runnerClassName);
  free(viewClassName);

  SetWindowPos(top, HWND_TOPMOST, 0, 0, 1000, 700, SWP_SHOWWINDOW);
  await waitUntil(tester, () async {
    if (GetForegroundWindow() == top) {
      return true;
    }
    _forceForeground(top);
    return GetForegroundWindow() == top;
  }, reason: 'test window must become the foreground window');
  await delay(800);
  await tester.pump();
  return (top: top, view: view);
}

/// Computes the on-screen (physical) position of the center of [finder]
/// inside the Flutter view window.
math.Point<int> screenPoint(WidgetTester tester, Finder finder, HWND view) {
  final centerLogical = tester.getCenter(finder);
  final dpr = tester.view.devicePixelRatio;
  final point = calloc<POINT>();
  try {
    point.ref.x = (centerLogical.dx * dpr).round();
    point.ref.y = (centerLogical.dy * dpr).round();
    ClientToScreen(view, point);
    return math.Point<int>(point.ref.x, point.ref.y);
  } finally {
    calloc.free(point);
  }
}

/// The color the screen shows at [point], as 0xRRGGBB.
int screenColor(math.Point<int> point) {
  final screen = GetDC(null);
  final bgr = GetPixel(screen, point.x, point.y);
  ReleaseDC(null, screen);
  return (bgr & 0xff) << 16 | (bgr & 0xff00) | (bgr >> 16 & 0xff);
}

/// The HWND holding keyboard focus on the foreground input queue.
HWND globalFocusHwnd() {
  final info = calloc<GUITHREADINFO>();
  try {
    info.ref.cbSize = sizeOf<GUITHREADINFO>();
    if (!GetGUIThreadInfo(0, info).value) {
      return HWND(nullptr);
    }
    return info.ref.hwndFocus;
  } finally {
    calloc.free(info);
  }
}

/// Brings [hwnd] to the foreground. Simulates an ALT tap first, which lifts
/// the SetForegroundWindow lock for the calling process (documented Win32
/// behavior), making this reliable on CI runners.
void _forceForeground(HWND hwnd) {
  final alt = calloc<INPUT>(2);
  try {
    alt[0].type = INPUT_KEYBOARD;
    alt[0].Anonymous.ki.wVk = VK_MENU;
    alt[1].type = INPUT_KEYBOARD;
    alt[1].Anonymous.ki.wVk = VK_MENU;
    alt[1].Anonymous.ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, alt, sizeOf<INPUT>());
  } finally {
    calloc.free(alt);
  }
  SetForegroundWindow(hwnd);
}

/// Sends a real (hardware-level) left mouse click at the given screen point.
void clickAt(math.Point<int> screenPoint) {
  final screenW = GetSystemMetrics(SM_CXSCREEN);
  final screenH = GetSystemMetrics(SM_CYSCREEN);
  final nx = (screenPoint.x * 65535 / (screenW - 1)).round();
  final ny = (screenPoint.y * 65535 / (screenH - 1)).round();

  final inputs = calloc<INPUT>(3);
  try {
    inputs[0].type = INPUT_MOUSE;
    inputs[0].Anonymous.mi.dx = nx;
    inputs[0].Anonymous.mi.dy = ny;
    inputs[0].Anonymous.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;

    inputs[1].type = INPUT_MOUSE;
    inputs[1].Anonymous.mi.dx = nx;
    inputs[1].Anonymous.mi.dy = ny;
    inputs[1].Anonymous.mi.dwFlags =
        MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_ABSOLUTE;

    inputs[2].type = INPUT_MOUSE;
    inputs[2].Anonymous.mi.dx = nx;
    inputs[2].Anonymous.mi.dy = ny;
    inputs[2].Anonymous.mi.dwFlags = MOUSEEVENTF_LEFTUP | MOUSEEVENTF_ABSOLUTE;

    SendInput(3, inputs, sizeOf<INPUT>());
  } finally {
    calloc.free(inputs);
  }
}

/// Sends real key taps for the given lowercase latin text.
void typeText(String text) {
  for (final codeUnit in text.toUpperCase().codeUnits) {
    final inputs = calloc<INPUT>(2);
    try {
      inputs[0].type = INPUT_KEYBOARD;
      inputs[0].Anonymous.ki.wVk = VIRTUAL_KEY(codeUnit);

      inputs[1].type = INPUT_KEYBOARD;
      inputs[1].Anonymous.ki.wVk = VIRTUAL_KEY(codeUnit);
      inputs[1].Anonymous.ki.dwFlags = KEYEVENTF_KEYUP;

      SendInput(2, inputs, sizeOf<INPUT>());
    } finally {
      calloc.free(inputs);
    }
  }
}

/// Waits in real time, also inside `testWidgets`.
Future<void> delay(int milliseconds) {
  return Future<void>.delayed(Duration(milliseconds: milliseconds));
}

/// Pumps frames until [condition] holds, and fails the test after [timeout].
/// [seen] tells in the failure what was there instead.
Future<void> waitUntil(
  WidgetTester tester,
  Future<bool> Function() condition, {
  Duration timeout = const Duration(seconds: 15),
  required String reason,
  String Function()? seen,
}) async {
  final deadline = DateTime.now().add(timeout);
  while (DateTime.now().isBefore(deadline)) {
    if (await condition()) {
      return;
    }
    await tester.pump(const Duration(milliseconds: 50));
    await delay(150);
  }
  fail(
    'Timed out waiting for: $reason'
    '${seen == null ? '' : '. Instead: ${seen()}'}',
  );
}
