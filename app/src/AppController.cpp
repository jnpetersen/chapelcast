#include "AppController.h"

#include "NdiLibrary.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

Q_LOGGING_CATEGORY(lcApp, "chapelcast.app")

using namespace chapelcast;

AppController::AppController(QObject* parent)
    : QObject(parent),
      cameraRing_(std::make_shared<AudioRing>(kSampleRate)),  // 1 s of headroom each
      mediaRing_(std::make_shared<AudioRing>(kSampleRate)),
      mixer_(std::make_shared<ProgramMixer>(cameraRing_, mediaRing_)),
      receiver_(cameraRing_),
      sacrament_(new SacramentSource(mediaRing_, this)),
      engine_(new OutputEngine(&receiver_, sacrament_, this)),
      audio_(new AudioOutput(mixer_, this)) {
  connect(&finder_, &NdiFinder::sourcesChanged, this, [this](const QStringList& names) {
    sources_ = names;
    emit sourcesChanged();
    // Connect to the building's camera as soon as it shows up.
    const QString want = wantedCamera();
    if (receiver_.sourceName().isEmpty() && !want.isEmpty() && names.contains(want)) connectSource(want);
  }, Qt::QueuedConnection);
  connect(engine_, &OutputEngine::liveSourceChanged, this, &AppController::onLiveSourceChanged,
          Qt::QueuedConnection);
  connect(sacrament_, &SacramentSource::changed, this, &AppController::sacramentChanged);

  meterTimer_.setInterval(66);
  connect(&meterTimer_, &QTimer::timeout, this, [this] {
    const double peak = audio_->takePeak();
    audioLevel_ = peak > audioLevel_ ? peak : audioLevel_ * 0.85;  // fast attack, slow release
    emit audioLevelChanged();
  });
  statusTimer_.setInterval(1000);
  connect(&statusTimer_, &QTimer::timeout, this, &AppController::statusChanged);

  // Reload when the settings file or the media folder changes (e.g. the STS drops in new images).
  reloadDebounce_.setSingleShot(true);
  reloadDebounce_.setInterval(500);
  connect(&reloadDebounce_, &QTimer::timeout, this, &AppController::reloadConfig);
  connect(&watcher_, &QFileSystemWatcher::fileChanged, &reloadDebounce_, qOverload<>(&QTimer::start));
  connect(&watcher_, &QFileSystemWatcher::directoryChanged, &reloadDebounce_, qOverload<>(&QTimer::start));

  presetFromZero_ = QSettings().value(QStringLiteral("presets/fromZero"), false).toBool();
  config_ = AppConfig::load(&configError_);
  applyConfig();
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

// ---- settings ---------------------------------------------------------------------------------

void AppController::applyConfig() {
  engine_->setFadeMs(config_.transitionMs);
  engine_->setStandbyText(config_.standbyText);
  sacrament_->apply(config_);
  if (engine_->requested() == LiveSource::Sacrament) sacrament_->start();

  // Re-arm the watcher (editors often replace the file, which drops the watch).
  if (!watcher_.files().isEmpty()) watcher_.removePaths(watcher_.files());
  if (!watcher_.directories().isEmpty()) watcher_.removePaths(watcher_.directories());
  if (QFileInfo::exists(AppConfig::filePath())) watcher_.addPath(AppConfig::filePath());
  watcher_.addPath(AppConfig::mediaFolder());

  // Building's camera changed? Switch to it.
  const QString want = wantedCamera();
  if (!want.isEmpty() && want != receiver_.sourceName() && sources_.contains(want)) connectSource(want);
  emit configChanged();
  emit presetsChanged();
}

void AppController::reloadConfig() {
  QString err;
  AppConfig loaded = AppConfig::load(&err);
  if (err.isEmpty()) {
    config_ = loaded;
    configError_.clear();
  } else {
    // A typo while editing must not wipe the presets or the sacrament choice mid-meeting.
    configError_ = err + QStringLiteral(" – still using the last good settings.");
  }
  applyConfig();
}

void AppController::saveConfig() {
  if (!configError_.isEmpty()) {
    // Never overwrite a settings file we couldn't read: the STS would lose their edits.
    qCWarning(lcApp) << "not saving settings while the file has a problem:" << configError_;
    return;
  }
  // Don't let our own write trigger a reload loop.
  watcher_.blockSignals(true);
  QString err;
  if (!config_.save(&err)) qCWarning(lcApp) << "could not save settings:" << err;
  watcher_.blockSignals(false);
}

QString AppController::wantedCamera() const {
  if (!config_.cameraNdiName.isEmpty()) return config_.cameraNdiName;
  return QSettings().value(QStringLiteral("camera/lastSource")).toString();
}

QVariantList AppController::presets() const {
  QVariantList list;
  for (const auto& p : config_.presets) list.append(QVariantMap{{"label", p.label}, {"number", p.number}});
  return list;
}

QString AppController::choiceType() const {
  return config_.wardChoice.type == WardChoice::Type::Video ? QStringLiteral("video") : QStringLiteral("images");
}

QVariantList AppController::libraryImages() const {
  // In the ward's order first (selected), then the rest (not selected).
  QStringList chosen = config_.wardChoice.images;
  if (chosen.isEmpty())
    for (const auto& i : config_.images) chosen << i.id;
  QVariantList list;
  const QDir media(AppConfig::mediaFolder());
  auto add = [&](const LibraryImage& i, bool selected) {
    const QString path = media.filePath(i.file);
    list.append(QVariantMap{{"id", i.id},
                            {"file", i.file},
                            {"url", QUrl::fromLocalFile(path)},
                            {"present", QFileInfo::exists(path)},
                            {"hasText", i.hasText},
                            {"selected", selected}});
  };
  for (const QString& id : chosen)
    if (const LibraryImage* i = config_.image(id)) add(*i, true);
  for (const auto& i : config_.images)
    if (!chosen.contains(i.id)) add(i, false);
  return list;
}

QStringList AppController::libraryImageOrder() const {
  QStringList ids;
  for (const auto& i : config_.images) ids << i.id;
  return ids;
}

QVariantList AppController::libraryVideos() const {
  QVariantList list;
  const QDir media(AppConfig::mediaFolder());
  for (const auto& v : config_.videos) {
    const QFileInfo fi(media.filePath(v.file));
    const bool present = fi.exists();
    const bool matches = present && (v.size <= 0 || fi.size() == v.size);
    list.append(QVariantMap{{"id", v.id},
                            {"title", v.title.isEmpty() ? v.file : v.title},
                            {"file", v.file},
                            {"present", present},
                            {"matches", matches},
                            {"selected", config_.wardChoice.type == WardChoice::Type::Video && config_.wardChoice.video == v.id}});
  }
  return list;
}

void AppController::chooseVideo(const QString& id) {
  if (!config_.video(id)) return;
  qCInfo(lcApp) << "ward chose sacrament video" << id;
  config_.wardChoice.type = WardChoice::Type::Video;
  config_.wardChoice.video = id;
  saveConfig();
  applyConfig();
}

void AppController::chooseImages(const QStringList& orderedIds) {
  QStringList valid;
  for (const QString& id : orderedIds)
    if (config_.image(id) && !valid.contains(id)) valid << id;
  qCInfo(lcApp) << "ward chose sacrament images" << valid;
  config_.wardChoice.type = WardChoice::Type::Images;
  config_.wardChoice.images = valid;
  saveConfig();
  applyConfig();
}

void AppController::setFadeMs(int ms) {
  ms = qBound(0, ms, 3000);
  if (ms == config_.transitionMs) return;
  config_.transitionMs = ms;
  engine_->setFadeMs(ms);
  saveConfig();
  emit configChanged();
}

void AppController::setPresetFromZero(bool fromZero) {
  if (fromZero == presetFromZero_) return;
  presetFromZero_ = fromZero;
  QSettings().setValue(QStringLiteral("presets/fromZero"), fromZero);
  emit presetsChanged();
}

// ---- operator actions -------------------------------------------------------------------------

void AppController::goCamera() {
  if (engine_->requested() == LiveSource::Camera) return;
  qCInfo(lcApp) << "operator: Camera";
  engine_->request(LiveSource::Camera);
  // Let the sacrament audio finish its 2 s fade-out before stopping the video.
  QTimer::singleShot(2500, this, [this] {
    if (engine_->requested() == LiveSource::Camera) sacrament_->stop();
  });
  emit liveChanged();
}

void AppController::goSacrament() {
  if (engine_->requested() == LiveSource::Sacrament) return;
  qCInfo(lcApp) << "operator: Sacrament -" << sacrament_->summary();
  sacrament_->start();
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

int AppController::presetSendNumber(int index) const {
  if (index < 0 || index >= config_.presets.size()) return -1;
  return qBound(0, config_.presets[index].number - (presetFromZero_ ? 1 : 0), 99);
}

bool AppController::recallPreset(int index) {
  const int n = presetSendNumber(index);
  if (n < 0) return false;
  qCInfo(lcApp) << "operator: preset" << config_.presets[index].label << "-> NDI preset" << n;
  return receiver_.recallPreset(n);
}

void AppController::connectSource(const QString& name) {
  if (name.isEmpty()) return;
  if (receiver_.start(name)) {
    QSettings().setValue(QStringLiteral("camera/lastSource"), name);
    if (config_.cameraNdiName != name) {
      config_.cameraNdiName = name;  // the STS sets this on the website later
      saveConfig();
    }
  }
  emit currentSourceChanged();
  emit statusChanged();
}

void AppController::onLiveSourceChanged(int source) {
  onAir_ = static_cast<LiveSource>(source);
  mixer_->setLive(onAir_);  // the mixer enforces the audio rules
  emit liveChanged();
  emit statusChanged();
}

// ---- status -----------------------------------------------------------------------------------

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
  if (src.isEmpty()) {
    const QString want = wantedCamera();
    return want.isEmpty() ? QStringLiteral("No camera set (choose one in Status)")
                          : QStringLiteral("Looking for %1 …").arg(want);
  }
  if (cameraReceiving()) return QStringLiteral("Camera connected");
  return QStringLiteral("Waiting for %1 …").arg(src);
}

QString AppController::logFolder() const {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("logs"));
}

QString AppController::version() const { return QCoreApplication::applicationVersion(); }

void AppController::openConfigFile() { QDesktopServices::openUrl(QUrl::fromLocalFile(AppConfig::filePath())); }
void AppController::openMediaFolder() { QDesktopServices::openUrl(QUrl::fromLocalFile(AppConfig::mediaFolder())); }
void AppController::openLogFolder() { QDesktopServices::openUrl(QUrl::fromLocalFile(logFolder())); }

void AppController::restartAudio() {
  audio_->start();
  emit statusChanged();
}

void AppController::attachPreview(PreviewItem* item) {
  if (item) connect(engine_, &OutputEngine::previewReady, item, &PreviewItem::setImage, Qt::QueuedConnection);
}

void AppController::attachCameraPreview(PreviewItem* item) {
  if (item)
    connect(engine_, &OutputEngine::cameraPreviewReady, item, &PreviewItem::setImage, Qt::QueuedConnection);
}
