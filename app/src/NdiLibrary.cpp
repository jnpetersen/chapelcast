#include "NdiLibrary.h"

#include "WinInstall.h"

#include <QDir>
#include <QLibrary>
#include <QLoggingCategory>
#include <QMutex>
#include <QStringList>

Q_LOGGING_CATEGORY(lcNdi, "chapelcast.ndi")

namespace {
QMutex g_mutex;
bool g_warned = false;
const NDIlib_v6* g_api = nullptr;
QString g_error;
QLibrary* g_lib = nullptr;

using LoadFn = const NDIlib_v6* (*)();

QStringList candidatePaths() {
  QStringList paths;
  const QByteArray dir = qgetenv(NDILIB_REDIST_FOLDER);
  if (!dir.isEmpty()) paths << QDir(QString::fromLocal8Bit(dir)).filePath(QStringLiteral(NDILIB_LIBRARY_NAME));
  // The runtime may have been installed while we were running: ask Windows for the current value.
  const QString now = WinInstall::machineEnvironment(QStringLiteral(NDILIB_REDIST_FOLDER));
  if (!now.isEmpty()) paths << QDir(now).filePath(QStringLiteral(NDILIB_LIBRARY_NAME));
  paths << QStringLiteral(NDILIB_LIBRARY_NAME);  // system search path / next to the exe
#if defined(__linux__)
  paths << QStringLiteral("/usr/local/lib/libndi.so.6") << QStringLiteral("/usr/lib/libndi.so.6");
#endif
  return paths;
}
}  // namespace

bool NdiLibrary::load() {
  QMutexLocker lock(&g_mutex);
  if (g_api) return true;
  g_error.clear();

  for (const QString& path : candidatePaths()) {
    auto* lib = new QLibrary(path);
    if (!lib->load()) {
      if (!g_warned) qCDebug(lcNdi) << "not found:" << path << lib->errorString();
      delete lib;
      continue;
    }
    auto fn = reinterpret_cast<LoadFn>(lib->resolve("NDIlib_v6_load"));
    if (!fn) fn = reinterpret_cast<LoadFn>(lib->resolve("NDIlib_v5_load"));
    const NDIlib_v6* api = fn ? fn() : nullptr;
    if (!api) {
      g_error = QStringLiteral("The NDI runtime at %1 is too old or damaged.").arg(path);
      lib->unload();
      delete lib;
      continue;
    }
    if (!api->initialize()) {
      g_error = QStringLiteral("This computer's processor is not supported by NDI.");
      lib->unload();
      delete lib;
      return false;
    }
    g_lib = lib;
    g_api = api;
    qCInfo(lcNdi) << "loaded NDI runtime from" << path << "version" << api->version();
    return true;
  }
  if (g_error.isEmpty())
    g_error = QStringLiteral("NDI Runtime is not installed.");
  if (!g_warned) qCWarning(lcNdi) << g_error;  // this is retried while Setup is waiting
  g_warned = true;
  return false;
}

// NDI has its own threads. They must be ended by NDI itself, or they can keep the program from ending.
void NdiLibrary::unload() {
  QMutexLocker lock(&g_mutex);
  if (g_api) g_api->destroy();
  g_api = nullptr;
}

const NDIlib_v6* NdiLibrary::api() {
  QMutexLocker lock(&g_mutex);
  return g_api;
}

QString NdiLibrary::error() {
  QMutexLocker lock(&g_mutex);
  return g_error;
}

QString NdiLibrary::version() {
  const NDIlib_v6* a = api();
  return a ? QString::fromUtf8(a->version()) : QString();
}
