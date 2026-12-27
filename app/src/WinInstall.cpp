#include "WinInstall.h"

#ifdef _WIN32

#include <QDir>

#include <windows.h>
//
#include <shellapi.h>
#include <softpub.h>
#include <wincrypt.h>
#include <wintrust.h>

#include <vector>

namespace {
const wchar_t* w(const QString& s) { return reinterpret_cast<const wchar_t*>(s.utf16()); }
}  // namespace

bool WinInstall::verifySignature(const QString& path, QString* signer, QString* error) {
  const QString native = QDir::toNativeSeparators(path);
  WINTRUST_FILE_INFO file{};
  file.cbStruct = sizeof(file);
  file.pcwszFilePath = w(native);

  WINTRUST_DATA data{};
  data.cbStruct = sizeof(data);
  data.dwUIChoice = WTD_UI_NONE;
  data.fdwRevocationChecks = WTD_REVOKE_NONE;  // chapel networks are often slow or filtered
  data.dwUnionChoice = WTD_CHOICE_FILE;
  data.pFile = &file;
  data.dwStateAction = WTD_STATEACTION_VERIFY;

  GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
  const LONG rc = WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);

  bool ok = rc == ERROR_SUCCESS;
  if (!ok) {
    if (error) *error = QStringLiteral("Windows could not verify who made it (code 0x%1)").arg(static_cast<quint32>(rc), 8, 16, QLatin1Char('0'));
  } else {
    // Take the name from the very certificate Windows just verified.
    CRYPT_PROVIDER_DATA* prov = WTHelperProvDataFromStateData(data.hWVTStateData);
    CRYPT_PROVIDER_SGNR* sgnr = prov ? WTHelperGetProvSignerFromChain(prov, 0, FALSE, 0) : nullptr;
    CRYPT_PROVIDER_CERT* cert = sgnr ? WTHelperGetProvCertFromChain(sgnr, 0) : nullptr;
    wchar_t name[512] = {};
    if (cert && cert->pCert &&
        CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name, 512) > 1) {
      if (signer) *signer = QString::fromWCharArray(name);
    } else {
      ok = false;
      if (error) *error = QStringLiteral("Windows could not read the publisher's name");
    }
  }
  data.dwStateAction = WTD_STATEACTION_CLOSE;
  WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
  return ok;
}

WinInstall::RunResult WinInstall::runElevated(const QString& program, const QString& arguments, bool hidden) {
  RunResult r;
  const QString native = QDir::toNativeSeparators(program);
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  SHELLEXECUTEINFOW info{};
  info.cbSize = sizeof(info);
  info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
  info.lpVerb = L"runas";
  info.lpFile = w(native);
  info.lpParameters = w(arguments);
  info.nShow = hidden ? SW_HIDE : SW_SHOWNORMAL;
  if (!ShellExecuteExW(&info)) {
    const DWORD e = GetLastError();
    r.declined = e == ERROR_CANCELLED;
    r.error = r.declined ? QStringLiteral("Windows asked for permission and the answer was No")
                         : QStringLiteral("Windows could not start it (error %1)").arg(e);
  } else {
    r.started = true;
    if (info.hProcess) {
      WaitForSingleObject(info.hProcess, INFINITE);
      DWORD code = 0;
      GetExitCodeProcess(info.hProcess, &code);
      r.exitCode = code;
      CloseHandle(info.hProcess);
    }
  }
  if (SUCCEEDED(com)) CoUninitialize();
  return r;
}

bool WinInstall::extractZip(const QString& zip, const QString& folder, QString* error) {
  wchar_t sys[MAX_PATH] = {};
  GetSystemDirectoryW(sys, MAX_PATH);
  const QString tar = QString::fromWCharArray(sys) + QStringLiteral("\\tar.exe");
  QString cmd = QStringLiteral("\"%1\" -xf \"%2\" -C \"%3\"")
                    .arg(tar, QDir::toNativeSeparators(zip), QDir::toNativeSeparators(folder));
  std::vector<wchar_t> buf(cmd.size() + 1, 0);
  cmd.toWCharArray(buf.data());
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(w(tar), buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    if (error) *error = QStringLiteral("Could not unpack the download (error %1)").arg(GetLastError());
    return false;
  }
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  if (code != 0 && error) *error = QStringLiteral("Could not unpack the download");
  return code == 0;
}

QString WinInstall::machineEnvironment(const QString& name) {
  wchar_t buf[2048] = {};
  DWORD size = sizeof(buf) - sizeof(wchar_t);
  const LONG rc = RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment",
                               w(name), RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, buf, &size);
  return rc == ERROR_SUCCESS ? QString::fromWCharArray(buf) : QString();
}

#else

bool WinInstall::verifySignature(const QString&, QString*, QString* error) {
  if (error) *error = QStringLiteral("Only available on Windows");
  return false;
}
WinInstall::RunResult WinInstall::runElevated(const QString&, const QString&, bool) {
  RunResult r;
  r.error = QStringLiteral("Only available on Windows");
  return r;
}
bool WinInstall::extractZip(const QString&, const QString&, QString* error) {
  if (error) *error = QStringLiteral("Only available on Windows");
  return false;
}
QString WinInstall::machineEnvironment(const QString&) { return {}; }

#endif
