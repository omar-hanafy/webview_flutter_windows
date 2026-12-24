// Stands in for Flutter's header of the same name. A plugin that is registered
// writes its name into the registrar.
#ifndef FLUTTER_PLUGIN_REGISTRAR_H_
#define FLUTTER_PLUGIN_REGISTRAR_H_

struct FlutterDesktopPluginRegistrar {
  const char* plugin;
};
typedef FlutterDesktopPluginRegistrar* FlutterDesktopPluginRegistrarRef;

#endif  // FLUTTER_PLUGIN_REGISTRAR_H_
