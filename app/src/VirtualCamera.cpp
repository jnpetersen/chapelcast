#include "VirtualCamera.h"

#include <QCoreApplication>
#include <QDir>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcVcam, "chapelcast.vcam")

#ifdef _WIN32
#include <windows.h>

namespace {
// Must match the CLSID in vcam/chapelcast_vcam.cpp.
constexpr wchar_t kClsidKey[] = L"CLSID\\{07AA9EAB-0111-4733-97C1-82D37A5E4469}\\InprocServer32";

using CreateFn = void*(__cdecl*)(int, int, float);
using DeleteFn = void(__cdecl*)(void*);
using SendFn = void(__cdecl*)(void*, const void*);
using ConnectedFn = bool(__cdecl*)(void*);

CreateFn pCreate = nullptr;
DeleteFn pDelete = nullptr;
SendFn pSend = nullptr;
ConnectedFn pConnected = nullptr;
}  // namespace

VirtualCamera::~VirtualCamera() { close(); }

bool VirtualCamera::isRegistered() {
  HKEY key = nullptr;
  const LONG rc = RegOpenKeyExW(HKEY_CLASSES_ROOT, kClsidKey, 0, KEY_READ, &key);
  if (rc == ERROR_SUCCESS) RegCloseKey(key);
  return rc == ERROR_SUCCESS;
}

bool VirtualCamera::open(int width, int height) {
  close();
  const QString path = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("chapelcast_vcam.dll"));
  HMODULE lib = LoadLibraryW(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(path).utf16()));
  if (!lib) {
    status_ = QStringLiteral("chapelcast_vcam.dll is missing next to ChapelCast.exe");
    qCWarning(lcVcam) << status_;
    return false;
  }
  pCreate = reinterpret_cast<CreateFn>(GetProcAddress(lib, "scCreateCamera"));
  pDelete = reinterpret_cast<DeleteFn>(GetProcAddress(lib, "scDeleteCamera"));
  pSend = reinterpret_cast<SendFn>(GetProcAddress(lib, "scSendFrame"));
  pConnected = reinterpret_cast<ConnectedFn>(GetProcAddress(lib, "scIsConnected"));
  if (!pCreate || !pDelete || !pSend || !pConnected) {
    status_ = QStringLiteral("chapelcast_vcam.dll is damaged (missing functions)");
    FreeLibrary(lib);
    return false;
  }
  lib_ = lib;
  // Framerate 0: we pace frames ourselves from the output clock.
  camera_ = pCreate(width, height, 0.0f);
  if (!camera_) {
    status_ = QStringLiteral("ChapelCast Camera is already in use (is ChapelCast open twice?)");
    qCWarning(lcVcam) << status_;
    return false;
  }
  status_ = isRegistered() ? QStringLiteral("Ready")
                           : QStringLiteral("Running, but not installed: run install.bat as administrator so Zoom can see it");
  qCInfo(lcVcam) << "virtual camera opened" << width << "x" << height << "-" << status_;
  return true;
}

void VirtualCamera::close() {
  if (camera_ && pDelete) pDelete(camera_);
  camera_ = nullptr;
  if (lib_) FreeLibrary(static_cast<HMODULE>(lib_));
  lib_ = nullptr;
}

void VirtualCamera::send(const uint8_t* bgr24) {
  if (camera_) pSend(camera_, bgr24);
}

bool VirtualCamera::isConnected() const { return camera_ && pConnected(camera_); }

#else  // !_WIN32: development stub

VirtualCamera::~VirtualCamera() { close(); }
bool VirtualCamera::isRegistered() { return false; }
bool VirtualCamera::open(int, int) {
  status_ = QStringLiteral("Virtual camera is only available on Windows");
  qCInfo(lcVcam) << status_;
  return false;
}
void VirtualCamera::close() {}
void VirtualCamera::send(const uint8_t*) {}
bool VirtualCamera::isConnected() const { return false; }

#endif
