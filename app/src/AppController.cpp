#include "AppController.h"

#include "NdiLibrary.h"
#include "PreviewItem.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QLoggingCategory>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

Q_LOGGING_CATEGORY(lcApp, "chapelcast.app")

using namespace chapelcast;

AppController::AppController(QObject* parent)
    : QObject(parent),
      ring_(std::make_shared<AudioRing>(kSampleRate)),  // 1 s of headroom
      receiver_(ring_),
      engine_(new OutputEngine(&receiver_, this)),
      audio_(new AudioOutput(ring_, this)) {
  connect(&finder_, &NdiFinder::sourcesChanged, this, [this](const QStringList& names) {
    sources_ = names;
    emit sourcesChanged();
    // Reconnect automatically to the camera used last time, as soon as it shows up.
    if (receiver_.sourceName().isEmpty() && !lastSource_.isEmpty() && names.contains(lastSource_))
      connectSource(lastSource_);
  }, Qt::QueuedConnection);
  connect(engine_, &OutputEngine::liveSourceChanged, this, &AppController::onLiveSourceChanged,
          Qt::QueuedConnection);

  meterTimer_.setInterval(66);
  connect(&meterTimer_, &QTimer::timeout, this, [this] {
    const double peak = audio_->takePeak();
    // Fast attack, slow release, like a hardware meter.
    audioLevel_ = peak > audioLevel_ ? peak : audioLevel_ * 0.85;
    emit audioLevelChanged();
  });
  statusTimer_.setInterval(1000);
  connect(&statusTimer_, &QTimer::timeout, this, &AppController::statusChanged);

  lastSource_ = QSettings().value(QStringLiteral("camera/lastSource")).toString();
}

AppController::~AppController() {
  finder_.stop();
  engine_->stop();
  audio_->stop();
  receiver_.stop();
}

void AppController::start() {
  qCInfo(lcApp) << "ChapelCast" << version() << "starting";
  NdiLibrary::load();
  finder_.start();
  engine_->start();
  audio_->start();
  audio_->setCameraAudioAllowed(false);  // nothing is live yet
  meterTimer_.start();
  statusTimer_.start();
  emit statusChanged();
}

void AppController::connectSource(const QString& name) {
  if (name.isEmpty()) return;
  if (receiver_.start(name)) {
    lastSource_ = name;
    QSettings().setValue(QStringLiteral("camera/lastSource"), name);
  }
  emit currentSourceChanged();
  emit statusChanged();
}

void AppController::setMuted(bool muted) {
  if (muted_ == muted) return;
  muted_ = muted;
  audio_->setMuted(muted);
  qCInfo(lcApp) << (muted ? "MUTED by operator" : "unmuted by operator");
  emit mutedChanged();
}

bool AppController::recallPreset(int preset) { return receiver_.recallPreset(preset); }

void AppController::attachPreview(PreviewItem* item) {
  if (item) connect(engine_, &OutputEngine::previewReady, item, &PreviewItem::setImage, Qt::QueuedConnection);
}

void AppController::onLiveSourceChanged(int source) {
  const auto live = static_cast<LiveSource>(source);
  cameraLive_ = live == LiveSource::Camera;
  // The plan's rule: camera audio is only ever heard while the camera itself is live.
  audio_->setCameraAudioAllowed(cameraAudioAllowed(live));
  emit liveChanged();
  emit statusChanged();
}

QString AppController::ndiStatus() const {
  if (!NdiLibrary::api()) return NdiLibrary::error();
  return QStringLiteral("NDI runtime %1").arg(NdiLibrary::version());
}

QString AppController::cameraStatus() const {
  const QString src = receiver_.sourceName();
  if (src.isEmpty()) return QStringLiteral("No camera selected");
  if (cameraLive_) return QStringLiteral("Receiving %1").arg(src);
  return QStringLiteral("Waiting for %1 …").arg(src);
}

QString AppController::zoomStatus() const {
  return engine_->zoomConnected() ? QStringLiteral("An app (e.g. Zoom) is using ChapelCast Camera")
                                  : QStringLiteral("No app is using ChapelCast Camera yet");
}

QString AppController::logFolder() const {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("logs"));
}

QString AppController::version() const { return QCoreApplication::applicationVersion(); }

void AppController::openLogFolder() { QDesktopServices::openUrl(QUrl::fromLocalFile(logFolder())); }

void AppController::restartAudio() {
  audio_->start();
  audio_->setMuted(muted_);
  audio_->setCameraAudioAllowed(cameraAudioAllowed(cameraLive_ ? LiveSource::Camera : LiveSource::StandBy));
  emit statusChanged();
}
