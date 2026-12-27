#pragma once
// Loads the NDI runtime at run time (installed separately, see Prereqs; we never ship it).

#include <cstddef>  // NDI headers use NULL without including it on non-Windows
#include <Processing.NDI.Lib.h>

#include <QString>

class NdiLibrary {
 public:
  // Loads and initializes the runtime. Safe to call repeatedly: it tries again until it works, so a
  // runtime installed while ChapelCast is open is picked up.
  static bool load();
  static void unload();  // at the very end, when nothing uses NDI any more
  // The NDI function table, or nullptr if load() failed.
  static const NDIlib_v6* api();
  // Human-readable reason when load() failed.
  static QString error();
  // Runtime version string, e.g. "NDI SDK WIN64 ... 6.1.1".
  static QString version();
};
