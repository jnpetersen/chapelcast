#include "Updater.h"

#include "WinInstall.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QVersionNumber>

#include <algorithm>

Q_LOGGING_CATEGORY(lcUpdate, "chapelcast.update")

namespace {
const char kFeed[] = "https://api.github.com/repos/jnpetersen/chapelcast/releases?per_page=20";
const char kPage[] = "https://github.com/jnpetersen/chapelcast/releases";
const char kDownloads[] = "https://github.com/jnpetersen/chapelcast/releases/download/";

QNetworkRequest request(const QString& url) {
  QNetworkRequest r{QUrl(url)};
  // HTTPS all the way: never follow a redirect to an unencrypted address.
  r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
  r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ChapelCast"));
  r.setTransferTimeout(30000);
  return r;
}
}  // namespace

Release Updater::newest(const QByteArray& json, const QString& current) {
  static const QRegularExpression name(QStringLiteral("^ChapelCast-Setup-(\\d+\\.\\d+\\.\\d+)\\.exe$"));
  static const QRegularExpression digest(QStringLiteral("^sha256:([0-9a-f]{64})$"));
  Release best;
  QVersionNumber bestVersion = QVersionNumber::fromString(current);
  for (const QJsonValue& v : QJsonDocument::fromJson(json).array()) {
    const QJsonObject release = v.toObject();
    if (release.value("draft").toBool() || release.value("prerelease").toBool()) continue;
    for (const QJsonValue& a : release.value("assets").toArray()) {
      const QJsonObject asset = a.toObject();
      const auto n = name.match(asset.value("name").toString());
      const auto d = digest.match(asset.value("digest").toString());
      const QString url = asset.value("browser_download_url").toString();
      if (!n.hasMatch() || !d.hasMatch() || !url.startsWith(QLatin1String(kDownloads))) continue;
      const QVersionNumber version = QVersionNumber::fromString(n.captured(1));
      if (version <= bestVersion) continue;
      bestVersion = version;
      best = {n.captured(1), url, d.captured(1), release.value("body").toString().trimmed(),
              static_cast<qint64>(asset.value("size").toDouble())};
    }
  }
  return best;
}

Updater::Updater(QObject* parent) : QObject(parent) {
  automatic_ = QSettings().value(QStringLiteral("updates/automatic"), true).toBool();
  checkTimer_.setInterval(12 * 60 * 60 * 1000);
  connect(&checkTimer_, &QTimer::timeout, this, &Updater::check);
  installTimer_.setInterval(200);
  connect(&installTimer_, &QTimer::timeout, this, &Updater::waitForInstaller);
}

Updater::~Updater() {
  if (reply_) {
    reply_->disconnect(this);
    reply_->abort();
  }
  WinInstall::closeHandle(installer_);
}

void Updater::start() {
  QDir(downloadFolder()).removeRecursively();  // the installer of the last update
  if (!automatic_) return;
  QTimer::singleShot(8000, this, [this] {
    if (automatic_ && !available()) check();
  });
  checkTimer_.start();
}

void Updater::setAutomatic(bool on) {
  if (on == automatic_) return;
  automatic_ = on;
  QSettings().setValue(QStringLiteral("updates/automatic"), on);
  if (on) {
    checkTimer_.start();
    check();
  } else {
    checkTimer_.stop();
  }
  emit changed();
}

void Updater::setBlocked(bool blocked) {
  if (blocked == blocked_) return;
  blocked_ = blocked;
  emit changed();
}

void Updater::set(const QString& state, const QString& message) {
  state_ = state;
  message_ = message;
  qCInfo(lcUpdate) << state << message;
  emit changed();
}

void Updater::openReleasePage() { QDesktopServices::openUrl(QUrl(QString::fromLatin1(kPage))); }

QString Updater::downloadFolder() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("update"));
}

// ---- looking ----------------------------------------------------------------------------------

void Updater::check() {
  if (checking_ || reply_ || installer_) return;
  checking_ = true;
  if (!available()) set(QStringLiteral("checking"));
  QNetworkReply* reply = net_.get(request(QString::fromLatin1(kFeed)));
  connect(reply, &QNetworkReply::finished, this, [this, reply] { onChecked(reply); });
}

void Updater::onChecked(QNetworkReply* reply) {
  reply->deleteLater();
  checking_ = false;
  if (reply_ || installer_) return;
  if (reply->error() != QNetworkReply::NoError) {
    qCInfo(lcUpdate) << "could not check:" << reply->errorString();
    // Not worth a warning: chapels often have no internet beyond Zoom.
    if (!available()) set(QStringLiteral("idle"), QStringLiteral("Couldn\u2019t check for a new version. Is there an internet connection?"));
    return;
  }
  release_ = newest(reply->readAll(), QCoreApplication::applicationVersion());
  if (available())
    set(QStringLiteral("available"));
  else
    set(QStringLiteral("current"), QStringLiteral("This is the newest version."));
}

// ---- installing -------------------------------------------------------------------------------

void Updater::update() {
  if (!available() || reply_ || installer_) return;
  if (blocked_) {
    set(QStringLiteral("available"), QStringLiteral("Zoom is using ChapelCast. Update after the meeting."));
    return;
  }
  QDir().mkpath(downloadFolder());
  file_ = std::make_unique<QFile>(QDir(downloadFolder()).filePath(QStringLiteral("ChapelCast-Setup-%1.exe").arg(release_.version)));
  if (!file_->open(QIODevice::WriteOnly)) {
    set(QStringLiteral("failed"), QStringLiteral("Can\u2019t save the download: %1").arg(file_->errorString()));
    return;
  }
  hash_ = std::make_unique<QCryptographicHash>(QCryptographicHash::Sha256);
  progress_ = 0;
  reply_ = net_.get(request(release_.url));
  connect(reply_, &QNetworkReply::readyRead, this, [this] {
    const QByteArray chunk = reply_->readAll();
    hash_->addData(chunk);
    if (file_->write(chunk) != chunk.size() || file_->pos() > release_.size) reply_->abort();
  });
  connect(reply_, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64) {
    progress_ = release_.size > 0 ? std::min(1.0, double(got) / double(release_.size)) : 0;
    emit changed();
  });
  connect(reply_, &QNetworkReply::finished, this, &Updater::onDownloaded);
  set(QStringLiteral("downloading"), QStringLiteral("Downloading version %1\u2026").arg(release_.version));
}

void Updater::cancel() {
  if (reply_) reply_->abort();
}

void Updater::onDownloaded() {
  QNetworkReply* reply = reply_;
  reply_ = nullptr;
  reply->deleteLater();
  const QByteArray rest = reply->readAll();
  hash_->addData(rest);
  const bool wrote = file_->write(rest) == rest.size() && file_->flush();
  const QString path = file_->fileName();
  file_.reset();

  QString error;
  if (reply->error() == QNetworkReply::OperationCanceledError)
    error = QStringLiteral("The download was stopped.");
  else if (reply->error() != QNetworkReply::NoError)
    error = QStringLiteral("The download failed (%1).").arg(reply->errorString());
  else if (!wrote)
    error = QStringLiteral("The download could not be saved. Is the disk full?");
  else if (QString::fromLatin1(hash_->result().toHex()) != release_.sha256)
    error = QStringLiteral("The download isn\u2019t the file that was published, so it was not run.");
  if (!error.isEmpty()) {
    QFile::remove(path);
    set(QStringLiteral("failed"), error);
    return;
  }
  if (blocked_) {  // a meeting started while it was downloading
    set(QStringLiteral("available"), QStringLiteral("Zoom is using ChapelCast. Update after the meeting."));
    return;
  }
  install(path);
}

void Updater::install(const QString& installer) {
  // Zoom keeps the ChapelCast Camera file open even when it isn't showing it; it can't be replaced then.
  const QString app = QCoreApplication::applicationDirPath();
  const QStringList users = WinInstall::programsUsing({app + QStringLiteral("/chapelcast_vcam.dll"),
                                                       app + QStringLiteral("/x86/chapelcast_vcam.dll")});
  if (!users.isEmpty()) {
    set(QStringLiteral("failed"), QStringLiteral("Close %1 first, then try again.").arg(users.join(QStringLiteral(" and "))));
    return;
  }
  QString error;
  installer_ = WinInstall::start(installer, QStringLiteral("/SILENT /NORESTART /NOCLOSEAPPLICATIONS /UPDATE=1"), &error);
  if (!installer_) {
    set(QStringLiteral("failed"), error + QStringLiteral("."));
    return;
  }
  set(QStringLiteral("installing"), QStringLiteral("Windows asks for permission, then ChapelCast closes, updates and opens again."));
  installTimer_.start();
}

// The installer announces itself once Windows has let it run. Until then the answer may still be No, and
// ChapelCast must stay open.
void Updater::waitForInstaller() {
  if (WinInstall::mutexExists(QStringLiteral("ChapelCastUpdating"))) {
    installTimer_.stop();
    qCInfo(lcUpdate) << "the installer is running: closing for the update";
    QCoreApplication::exit(0);  // not quit(): an open window could refuse that
    return;
  }
  if (WinInstall::isRunning(installer_)) return;
  installTimer_.stop();
  WinInstall::closeHandle(installer_);
  installer_ = nullptr;
  set(QStringLiteral("failed"), QStringLiteral("The update was not installed. Windows needs your permission for it."));
}
