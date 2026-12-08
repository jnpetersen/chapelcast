#include "AppController.h"

#include "NdiLibrary.h"

#include <chapelcast/Presets.h>

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QLoggingCategory>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

Q_LOGGING_CATEGORY(lcApp, "chapelcast.app")

using namespace chapelcast;

namespace {
QString defaultSacramentFile() {
  // Test default: video.mp4 next to ChapelCast.exe (e.g. C:\ChapelCast\video.mp4).
  return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("video.mp4"));
}
}  // namespace

AppController::AppController(QObject* parent)
    : QObject(parent),
      cameraRing_(std::make_shared<AudioRing>(kSampleRate)),  // 1 s of headroom each
      mediaRing_(std::make_shared<AudioRing>(kSampleRate)),
      mixer_(std::make_shared<ProgramMixer>(cameraRing_, mediaRing_)),
      receiver_(cameraRing_),
      media_(new MediaSource(mediaRing_, this)),
      engine_(new OutputEngine(&receiver_, media_, this)),
      audio_(new AudioOutput(mixer_, this)) {
  connect(&finder_, &NdiFinder::sourcesChanged, this, [this](const QStringList& names) {
    sources_ = names;
    emit sourcesChanged();
    // Reconnect automatically to the camera used last time, as soon as it shows up.
    if (receiver_.sourceName().isEmpty() && !lastSource_.isEmpty() && names.contains(lastSource_))
      connectSource(lastSource_);
  }, Qt::QueuedConnection);
  connect(engine_, &OutputEngine::liveSourceChanged, this, &AppController::onLiveSourceChanged,
          Qt::QueuedConnection);
  connect(media_, &MediaSource::statusChanged, this, &AppController::sacramentChanged);

  meterTimer_.setInterval(66);
  connect(&meterTimer_, &QTimer::timeout, this, [this] {
    const double peak = audio_->takePeak();
    // Fast attack, slow release, like a hardware meter.
    audioLevel_ = peak > audioLevel_ ? peak : audioLevel_ * 0.85;
    emit audioLevelChanged();
  });
  statusTimer_.setInterval(1000);
  connect(&statusTimer_, &QTimer::timeout, this, &AppController::statusChanged);

  QSettings s;
  lastSource_ = s.value(QStringLiteral("camera/lastSource")).toString();
  presetFirst_ = s.value(QStringLiteral("presets/first"), 1).toInt();
  presetFromZero_ = s.value(QStringLiteral("presets/fromZero"), false).toBool();
  fadeMs_ = s.value(QStringLiteral("output/fadeMs"), 750).toInt();
  engine_->setFadeMs(fadeMs_);
  media_->setFile(s.value(QStringLiteral("sacrament/file"), defaultSacramentFile()).toString());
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

void AppController::goCamera() {
  if (engine_->requested() == LiveSource::Camera) return;
  qCInfo(lcApp) << "operator: Camera";
  engine_->request(LiveSource::Camera);
  // Let the sacrament audio finish its 2 s fade-out before pausing the video.
  QTimer::singleShot(2500, this, [this] {
    if (engine_->requested() == LiveSource::Camera) media_->pause();
  });
  emit liveChanged();
}

void AppController::goSacrament() {
  if (engine_->requested() == LiveSource::Sacrament) return;
  qCInfo(lcApp) << "operator: Sacrament";
  media_->play();
  engine_->request(LiveSource::Sacrament);
  emit liveChanged();
}

void AppController::setMuted(bool muted) {
  if (muted_ == muted) return;
  muted_ = muted;
  mixer_->setMuted(muted);
  qCInfo(lcApp) << (muted ? "MUTED by operator" : "unmuted by operator");
  emit mutedChanged();
}

int AppController::presetNumber(int index) const { return presetNumberFor(presetFirst_, index, presetFromZero_); }

bool AppController::recallPresetButton(int index) {
  const int n = presetNumber(index);
  qCInfo(lcApp) << "operator: preset button" << presetFirst_ + index << "-> sending NDI preset" << n;
  return receiver_.recallPreset(n);
}

void AppController::setPresetFirst(int first) {
  first = qBound(0, first, 99 - (kPresetButtons - 1));
  if (first == presetFirst_) return;
  presetFirst_ = first;
  QSettings().setValue(QStringLiteral("presets/first"), first);
  emit presetsChanged();
}

void AppController::setPresetFromZero(bool fromZero) {
  if (fromZero == presetFromZero_) return;
  presetFromZero_ = fromZero;
  QSettings().setValue(QStringLiteral("presets/fromZero"), fromZero);
  emit presetsChanged();
}

void AppController::setFadeMs(int ms) {
  ms = qBound(0, ms, 3000);
  if (ms == fadeMs_) return;
  fadeMs_ = ms;
  engine_->setFadeMs(ms);
  QSettings().setValue(QStringLiteral("output/fadeMs"), ms);
  emit fadeChanged();
}

void AppController::setSacramentFile(const QString& path) {
  const QString clean = QDir::toNativeSeparators(path.trimmed());
  QSettings().setValue(QStringLiteral("sacrament/file"), clean);
  media_->setFile(clean);
  if (engine_->requested() == LiveSource::Sacrament) media_->play();
  emit sacramentChanged();
}

void AppController::setSacramentFileUrl(const QUrl& url) { setSacramentFile(url.toLocalFile()); }

void AppController::attachPreview(PreviewItem* item) {
  if (item) connect(engine_, &OutputEngine::previewReady, item, &PreviewItem::setImage, Qt::QueuedConnection);
}

void AppController::attachCameraPreview(PreviewItem* item) {
  if (item)
    connect(engine_, &OutputEngine::cameraPreviewReady, item, &PreviewItem::setImage, Qt::QueuedConnection);
}

void AppController::onLiveSourceChanged(int source) {
  onAir_ = static_cast<LiveSource>(source);
  // The mixer applies the plan's audio rules: camera audio only while the camera is on air,
  // sacrament audio only while the sacrament screen is on air, silence on the stand-by screen.
  mixer_->setLive(onAir_);
  emit liveChanged();
  emit statusChanged();
}

QString AppController::onAir() const {
  switch (onAir_) {
    case LiveSource::Camera: return QStringLiteral("camera");
    case LiveSource::Sacrament: return QStringLiteral("sacrament");
    case LiveSource::StandBy: return QStringLiteral("standby");
  }
  return {};
}

QString AppController::requested() const {
  return engine_->requested() == LiveSource::Sacrament ? QStringLiteral("sacrament") : QStringLiteral("camera");
}

QString AppController::ndiStatus() const {
  if (!NdiLibrary::api()) return NdiLibrary::error();
  return QStringLiteral("NDI runtime %1").arg(NdiLibrary::version());
}

QString AppController::cameraStatus() const {
  const QString src = receiver_.sourceName();
  if (src.isEmpty()) return QStringLiteral("No camera selected");
  if (receiver_.msSinceLastVideo() < OutputEngine::kCameraLostMs) return QStringLiteral("Receiving %1").arg(src);
  return QStringLiteral("Waiting for %1 \u2026").arg(src);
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
  emit statusChanged();
}
