#include "Prereqs.h"

#include "AudioOutput.h"
#include "NdiLibrary.h"
#include "VirtualCamera.h"
#include "WinInstall.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QUrl>

Q_LOGGING_CATEGORY(lcPrereq, "chapelcast.setup")

namespace {

struct Source {
  const char* id;
  const char* name;
  const char* why;
  const char* credit;
  const char* page;      // for "Open download page"
  const char* url;       // direct download ("" = nothing to download)
  const char* fileName;
  const char* sha256;    // set when the address always serves the same file
  const char* signers;   // accepted publishers, separated by |
};

// Order matches Prereqs::Id.
const Source kSources[] = {
    {"ndi", "NDI Runtime", "For network (NDI) cameras such as BirdDog. Not needed for a USB or built-in camera.",
     "Made by Vizrt NDI AB. Its installer shows the NDI license to accept.", "https://ndi.video/tools/",
     "https://downloads.ndi.tv/SDK/NDI_SDK/NDI%206%20Runtime.exe", "NDI-Runtime.exe", "",
     "Vizrt|NDI AB|NewTek"},
    {"vbcable", "VB-CABLE", "The virtual microphone that carries the sound into Zoom.",
     "By VB-Audio (www.vb-cable.com). It is donationware: if it is useful to you, please donate to VB-Audio.",
     "https://vb-audio.com/Cable/", "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip",
     "VBCABLE_Driver_Pack46.zip", "bc44e8974191a5a2427d6c979e2dab08dbb09925f3f435dfa2f0ba3e45b6eb90",
     "Burel|VB-Audio"},
    {"camera", "ChapelCast Camera", "The webcam that Zoom sees.", "Part of ChapelCast.", "", "", "", "", ""},
};

bool signerAccepted(const Source& s, const QString& signer) {
  const QStringList names = QString::fromLatin1(s.signers).split(QLatin1Char('|'));
  for (const QString& n : names)
    if (signer.contains(n, Qt::CaseInsensitive)) return true;
  return false;
}

}  // namespace

Prereqs::Prereqs(QObject* parent) : QObject(parent) {
  // Notice when the user installs something by hand from the maker's page.
  recheckTimer_.setInterval(4000);
  connect(&recheckTimer_, &QTimer::timeout, this, &Prereqs::recheck);
  recheckTimer_.start();
}

Prereqs::~Prereqs() {
  if (reply_) reply_->abort();
  if (worker_.joinable()) worker_.join();
}

Prereqs::Id Prereqs::idFrom(const QString& s) {
  for (int i = 0; i < Count; ++i)
    if (s == QLatin1String(kSources[i].id)) return static_cast<Id>(i);
  return None;
}

bool Prereqs::detect(Id id) {
  switch (id) {
    case Ndi: return NdiLibrary::load();
    case VbCable: return AudioOutput::vbCableInstalled();
    case Camera: return VirtualCamera::isRegistered();
    default: return false;
  }
}

QVariantList Prereqs::items() const {
  QVariantList list;
  for (int i = 0; i < Count; ++i) {
    const Item& it = items_[i];
    list.append(QVariantMap{{"id", kSources[i].id},
                            {"name", kSources[i].name},
                            {"why", kSources[i].why},
                            {"credit", kSources[i].credit},
                            {"page", kSources[i].page},
                            {"ok", it.ok},
                            {"needed", needed(static_cast<Id>(i))},
                            {"state", it.state},
                            {"message", it.message},
                            {"progress", it.progress}});
  }
  return list;
}

bool Prereqs::allOk() const {
  for (int i = 0; i < Count; ++i)
    if (!items_[i].ok && needed(static_cast<Id>(i))) return false;
  return true;
}

bool Prereqs::isOk(const QString& id) const {
  const Id i = idFrom(id);
  return i != None && items_[i].ok;
}
QString Prereqs::message(const QString& id) const {
  const Id i = idFrom(id);
  return i == None ? QString() : items_[i].message;
}
QString Prereqs::state(const QString& id) const {
  const Id i = idFrom(id);
  return i == None ? QString() : items_[i].state;
}

void Prereqs::set(Id id, const QString& state, const QString& message) {
  items_[id].state = state;
  items_[id].message = message;
  qCInfo(lcPrereq) << kSources[id].name << "-" << state << message;
  emit changed();
}

void Prereqs::recheck() {
  bool any = false;
  for (int i = 0; i < Count; ++i) {
    if (i == busy_) continue;
    const bool ok = detect(static_cast<Id>(i));
    if (ok == items_[i].ok) continue;
    items_[i].ok = ok;
    set(static_cast<Id>(i), ok ? QStringLiteral("ok") : QStringLiteral("missing"), QString());
    any = true;
    if (ok) emit installed(QString::fromLatin1(kSources[i].id));
  }
  const bool isDefault = AudioOutput::vbCableIsDefaultSpeaker();
  if (isDefault != cableIsDefault_) {
    cableIsDefault_ = isDefault;
    any = true;
  }
  if (any) emit changed();
}

QString Prereqs::workFolder() const {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("downloads"));
}

void Prereqs::openPage(const QString& id) {
  const Id i = idFrom(id);
  if (i != None && kSources[i].page[0]) QDesktopServices::openUrl(QUrl(QString::fromLatin1(kSources[i].page)));
}

void Prereqs::setNdiNeeded(bool needed) {
  if (needed == ndiNeeded_) return;
  ndiNeeded_ = needed;
  emit changed();
}

void Prereqs::openSoundSettings() { QDesktopServices::openUrl(QUrl(QStringLiteral("ms-settings:sound"))); }

void Prereqs::installMissing() {
  if (busy()) return;
  queueAll_ = true;
  for (int i = 0; i < Count; ++i)
    if (!items_[i].ok && needed(static_cast<Id>(i)) && items_[i].state != QLatin1String("restart")) {
      install(QString::fromLatin1(kSources[i].id));
      return;
    }
  queueAll_ = false;
}

void Prereqs::install(const QString& id) {
  const Id i = idFrom(id);
  if (i == None || busy()) return;
  if (worker_.joinable()) worker_.join();
  busy_ = i;
  items_[i].progress = 0;
  if (i == Camera)
    runCameraRepair();
  else
    startDownload(i);
}

void Prereqs::cancelDownload() {
  queueAll_ = false;
  if (reply_) reply_->abort();
}

void Prereqs::startDownload(Id id) {
  const Source& s = kSources[id];
  QDir().mkpath(workFolder());
  file_ = std::make_unique<QFile>(QDir(workFolder()).filePath(QString::fromLatin1(s.fileName)));
  if (!file_->open(QIODevice::WriteOnly)) {
    set(id, QStringLiteral("failed"), QStringLiteral("Can\u2019t save the download: %1").arg(file_->errorString()));
    finish(id, false);
    return;
  }
  hash_ = std::make_unique<QCryptographicHash>(QCryptographicHash::Sha256);
  QNetworkRequest req(QUrl(QString::fromLatin1(s.url)));
  // HTTPS all the way: never follow a redirect to an unencrypted address.
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
  req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ChapelCast"));
  req.setTransferTimeout(30000);
  reply_ = net_.get(req);
  connect(reply_, &QNetworkReply::readyRead, this, [this] {
    const QByteArray chunk = reply_->readAll();
    hash_->addData(chunk);
    if (file_->write(chunk) != chunk.size()) reply_->abort();  // disk full
  });
  connect(reply_, &QNetworkReply::downloadProgress, this, [this, id](qint64 got, qint64 total) {
    items_[id].progress = total > 0 ? double(got) / double(total) : 0;
    emit changed();
  });
  connect(reply_, &QNetworkReply::finished, this, [this, id] { onDownloaded(id); });
  set(id, QStringLiteral("downloading"), QStringLiteral("Downloading from %1\u2026").arg(req.url().host()));
}

void Prereqs::onDownloaded(Id id) {
  const Source& s = kSources[id];
  QNetworkReply* reply = reply_;
  reply_ = nullptr;
  reply->deleteLater();
  const QByteArray rest = reply->readAll();
  hash_->addData(rest);
  const bool wrote = file_->write(rest) == rest.size() && file_->flush();
  const QString path = file_->fileName();
  file_->close();

  QString error;
  if (reply->error() == QNetworkReply::OperationCanceledError && wrote)
    error = QStringLiteral("The download was stopped.");
  else if (reply->error() != QNetworkReply::NoError)
    error = QStringLiteral("The download failed (%1). Check the internet connection, or use the download page.").arg(reply->errorString());
  else if (!wrote)
    error = QStringLiteral("The download could not be saved. Is the disk full?");
  else if (s.sha256[0] && hash_->result().toHex() != QByteArray(s.sha256))
    error = QStringLiteral("The downloaded file isn\u2019t the one ChapelCast expects, so it was not run. Use the download page instead.");
  if (!error.isEmpty()) {
    QFile::remove(path);
    set(id, QStringLiteral("failed"), error);
    finish(id, false);
    return;
  }
  runInstaller(id, path);
}

void Prereqs::runInstaller(Id id, const QString& file) {
  set(id, QStringLiteral("installing"),
      id == Ndi ? QStringLiteral("Follow the NDI installer. Windows will ask for permission first.")
                : QStringLiteral("Installing. Windows will ask for permission, and may ask whether to trust VB-Audio: choose Install."));
  const bool unattended = unattended_;
  worker_ = std::thread([this, id, file, unattended] {
    const Source& s = kSources[id];
    QString program = file;
    QString error;
    bool ok = true;
    if (file.endsWith(QLatin1String(".zip"))) {
      const QString dir = file.chopped(4);
      QDir(dir).removeRecursively();
      QDir().mkpath(dir);
      ok = WinInstall::extractZip(file, dir, &error);
      program = QDir(dir).filePath(QStringLiteral("VBCABLE_Setup_x64.exe"));
    }
    // Keep the file open (others may read but not change it) from the check until it has run.
    QFile lock(program);
    if (ok && !lock.open(QIODevice::ReadOnly)) {
      ok = false;
      error = QStringLiteral("The installer is missing from the download");
    }
    QString signer;
    if (ok) ok = WinInstall::verifySignature(program, &signer, &error);
    if (ok && !signerAccepted(s, signer)) {
      ok = false;
      error = QStringLiteral("The installer is signed by \u201c%1\u201d, which ChapelCast doesn\u2019t expect, so it was not run").arg(signer);
    }
    if (ok) {
      qCInfo(lcPrereq) << s.name << "installer signed by" << signer;
      QString args;
      if (id == VbCable) args = QStringLiteral("-i -h");
      if (id == Ndi && unattended) args = QStringLiteral("/VERYSILENT /SUPPRESSMSGBOXES /NORESTART");
      const auto r = WinInstall::runElevated(program, args, false);
      qCInfo(lcPrereq) << s.name << "installer finished: started" << r.started << "exit code" << r.exitCode << r.error;
      ok = r.started;
      error = r.error;
    }
    lock.close();
    QMetaObject::invokeMethod(this, [this, id, ok, error] { afterInstaller(id, ok, error); }, Qt::QueuedConnection);
  });
}

void Prereqs::runCameraRepair() {
  set(Camera, QStringLiteral("installing"), QStringLiteral("Windows will ask for permission."));
  worker_ = std::thread([this] {
    const QDir dir(QCoreApplication::applicationDirPath());
    const QString x64 = QDir::toNativeSeparators(dir.filePath(QStringLiteral("chapelcast_vcam.dll")));
    const QString x86 = QDir::toNativeSeparators(dir.filePath(QStringLiteral("x86/chapelcast_vcam.dll")));
    const QString win = QDir::toNativeSeparators(qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows")));
    QString error;
    bool ok = QFile::exists(x64);
    if (!ok) {
      error = QStringLiteral("chapelcast_vcam.dll is missing. Run the ChapelCast installer again.");
    } else {
      const auto r = WinInstall::runElevated(
          win + QStringLiteral("\\System32\\cmd.exe"),
          QStringLiteral("/d /c \"\"%1\\System32\\regsvr32.exe\" /s \"%2\" & \"%1\\SysWOW64\\regsvr32.exe\" /s \"%3\"\"").arg(win, x64, x86),
          true);
      ok = r.started;
      error = r.error;
    }
    QMetaObject::invokeMethod(this, [this, ok, error] { afterInstaller(Camera, ok, error); }, Qt::QueuedConnection);
  });
}

void Prereqs::afterInstaller(Id id, bool ok, const QString& error) {
  if (worker_.joinable()) worker_.join();
  if (!ok) {
    set(id, QStringLiteral("failed"), error + QStringLiteral("."));
    finish(id, false);
    return;
  }
  waitForDevice(id, id == VbCable ? 15 : 3);
}

// A new audio device takes a few seconds to appear.
void Prereqs::waitForDevice(Id id, int triesLeft) {
  if (detect(id)) {
    items_[id].ok = true;
    set(id, QStringLiteral("ok"), QString());
    emit installed(QString::fromLatin1(kSources[id].id));
    finish(id, true);
    return;
  }
  if (triesLeft > 0) {
    QTimer::singleShot(1000, this, [this, id, triesLeft] { waitForDevice(id, triesLeft - 1); });
    return;
  }
  if (id == VbCable)
    set(id, QStringLiteral("restart"), QStringLiteral("VB-CABLE isn\u2019t showing yet. Restart the computer, then open ChapelCast again."));
  else
    set(id, QStringLiteral("failed"), QStringLiteral("It still isn\u2019t installed. Try again, or use the download page."));
  finish(id, false);
}

void Prereqs::finish(Id id, bool ok) {
  if (kSources[id].fileName[0]) {  // tidy up the downloads
    const QString f = QDir(workFolder()).filePath(QString::fromLatin1(kSources[id].fileName));
    QFile::remove(f);
    if (f.endsWith(QLatin1String(".zip"))) QDir(f.chopped(4)).removeRecursively();
  }
  busy_ = None;
  recheck();
  emit changed();
  emit finished(QString::fromLatin1(kSources[id].id), ok);
  if (queueAll_) {
    if (ok)
      installMissing();
    else
      queueAll_ = false;  // stop and let the user read the message
  }
}
