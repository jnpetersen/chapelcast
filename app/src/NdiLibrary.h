#pragma once
// Loads the NDI runtime at run time (the user installs "NDI Runtime"/NDI Tools; we never ship it).

#include <cstddef>  // NDI headers use NULL without including it on non-Windows
#include <Processing.NDI.Lib.h>

#include <QString>

class NdiLibrary {
 public:
  // Loads and initializes the runtime once. Safe to call repeatedly.
  static bool load();
  // The NDI function table, or nullptr if load() failed.
  static const NDIlib_v6* api();
  // Human-readable reason when load() failed.
  static QString error();
  // Runtime version string, e.g. "NDI SDK WIN64 ... 6.1.1".
  static QString version();
  // Where users can download the runtime.
  static QString downloadUrl() {
    const QString url = QStringLiteral(NDILIB_REDIST_URL);
    return url.isEmpty() ? QStringLiteral("https://ndi.video/tools/") : url;
  }
};
