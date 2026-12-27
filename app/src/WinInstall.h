#pragma once
// Windows-only helpers for installing the software ChapelCast needs. On other systems they fail
// with a readable message so the rest of the app can be developed there.

#include <QString>
#include <QStringList>

namespace WinInstall {

// Checks the file's Authenticode signature with Windows. On success `signer` is the publisher name.
bool verifySignature(const QString& path, QString* signer, QString* error);

struct RunResult {
  bool started = false;
  bool declined = false;  // the user said No to the administrator prompt
  unsigned long exitCode = 0;
  QString error;
};
// Runs a program as administrator (Windows asks the user) and waits for it to finish. Blocking.
RunResult runElevated(const QString& program, const QString& arguments, bool hidden);

// Extracts a .zip with the tar.exe that ships with Windows 10 and later. Blocking.
bool extractZip(const QString& zip, const QString& folder, QString* error);

// A machine-wide environment variable as it is *now* (installers change it while we are running).
QString machineEnvironment(const QString& name);

}  // namespace WinInstall
