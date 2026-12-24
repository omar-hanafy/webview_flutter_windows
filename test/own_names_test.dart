import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:webview_flutter_windows/webview_flutter_windows.dart';

/// All plugins of an app share one registrant, one linker, one set of platform
/// channels and one top-level build folder. Whatever this plugin puts there
/// carries the name of its package, which no other plugin can have.
void main() {
  final pubspec = File('pubspec.yaml').readAsStringSync();
  String field(String key) =>
      RegExp('^ *$key: (\\S+)', multiLine: true).firstMatch(pubspec)![1]!;

  final name = field('name');
  final words = name.split('_').map((w) => w[0].toUpperCase() + w.substring(1));
  final pluginClass = '${words.join()}Plugin';

  test('the plugin class', () {
    expect(field('pluginClass'), pluginClass);
  });

  test('the public headers and the only exported function', () {
    final exports = <(String, String)>[];
    final root = Directory('windows/include').uri;
    for (final file in _filesIn('windows/include')) {
      final header = file.readAsStringSync();
      expect(
        RegExp(r'#ifndef (\w+)').firstMatch(header)![1],
        startsWith('FLUTTER_PLUGIN_${name.toUpperCase()}_'),
        reason: 'the include guard of ${file.path}',
      );
      for (final function in RegExp(
        r'FLUTTER_PLUGIN_EXPORT\s+\w+\s+(\w+)\(',
      ).allMatches(header)) {
        exports.add((file.uri.path.substring(root.path.length), function[1]!));
      }
    }
    expect(exports, [
      ('$name/${name}_plugin.h', '${pluginClass}RegisterWithRegistrar'),
    ]);
  });

  test('nothing in the top-level build folder', () {
    final uses = [
      for (final file in _filesIn('windows'))
        if (file.path.endsWith('CMakeLists.txt') ||
            file.path.endsWith('.cmake'))
          // The native tests are a project of their own.
          if (!file.uri.path.startsWith('windows/test/'))
            for (final line in file.readAsLinesSync())
              if (line.contains(r'${CMAKE_BINARY_DIR}')) line.trim(),
    ];
    // Where versions up to 1.3.3 left their nuget.exe, which is removed.
    expect(uses, [r'set(_old_nuget "${CMAKE_BINARY_DIR}/nuget.exe")']);
  });

  test('every channel', () async {
    final messenger =
        TestWidgetsFlutterBinding.ensureInitialized().defaultBinaryMessenger;
    const codec = StandardMethodCodec();
    final channels = <String>{};
    messenger.allMessagesHandler = (channel, handler, message) async {
      if (channel.startsWith('flutter/')) return handler?.call(message);
      channels.add(channel);
      return codec.encodeSuccessEnvelope(
        codec.decodeMethodCall(message).method == 'initialize'
            ? {'textureId': 7}
            : null,
      );
    };
    addTearDown(() => messenger.allMessagesHandler = null);

    await WebviewController.initializeEnvironment();
    final controller = WebviewController();
    await controller.initialize();
    await controller.loadUrl('https://flutter.dev');
    await controller.dispose();

    expect(channels, {name, '$name/7', '$name/7/events'});
  });
}

Iterable<File> _filesIn(String folder) =>
    Directory(folder).listSync(recursive: true).whereType<File>();
