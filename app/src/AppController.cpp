#include "AppController.h"

#include "DesignRenderer.h"
#include "MediaImport.h"
#include "NdiLibrary.h"

#include <chapelcast/VideoConvert.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSaveFile>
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
      local_(new LocalCamera(cameraRing_, this)),
      sacrament_(new SacramentSource(mediaRing_, this)),
      engine_(new OutputEngine(sacrament_, this)),
      audio_(new AudioOutput(mixer_, this)) {
  auto monitor = std::make_shared<MonitorFeed>();
  mixer_->setMonitor(monitor);
  listen_ = new LocalListen(monitor, this);
  const QSettings saved;
  listen_->setDevice({saved.value(QStringLiteral("listen/id")).toString(), saved.value(QStringLiteral("listen/name")).toString()});
  connect(listen_, &LocalListen::changed, this, &AppController::listenChanged);
  connect(&finder_, &NdiFinder::sourcesChanged, this, [this](const QStringList& names) {
    sources_ = names;
    emit sourcesChanged();
    // Connect to the building's camera as soon as it shows up.
    if (receiver_.sourceName().isEmpty()) connectWanted();
  }, Qt::QueuedConnection);
  connect(engine_, &OutputEngine::liveSourceChanged, this, &AppController::onLiveSourceChanged,
          Qt::QueuedConnection);
  connect(sacrament_, &SacramentSource::changed, this, &AppController::sacramentChanged);
  connect(&setup_, &Prereqs::installed, this, &AppController::onInstalled);
  connect(&setup_, &Prereqs::changed, this, &AppController::statusChanged);

  meterTimer_.setInterval(66);
  connect(&meterTimer_, &QTimer::timeout, this, [this] {
    const double peak = audio_->takePeak();
    audioLevel_ = peak > audioLevel_ ? peak : audioLevel_ * 0.85;  // fast attack, slow release
    emit audioLevelChanged();
  });
  statusTimer_.setInterval(1000);
  connect(&statusTimer_, &QTimer::timeout, this, [this] {
    local_->poll();
    listen_->poll();
    updater_.setBlocked(engine_->zoomConnected());
    rememberSteering();
    if (++ticks_ % 3 == 0) refreshLocalDevices();
    emit statusChanged();
  });

  // Reload when the settings file or the media folder changes (someone drops in a new picture).
  reloadDebounce_.setSingleShot(true);
  reloadDebounce_.setInterval(500);
  connect(&reloadDebounce_, &QTimer::timeout, this, &AppController::reloadConfig);
  connect(&watcher_, &QFileSystemWatcher::fileChanged, &reloadDebounce_, qOverload<>(&QTimer::start));
  connect(&watcher_, &QFileSystemWatcher::directoryChanged, &reloadDebounce_, qOverload<>(&QTimer::start));

  connect(this, &AppController::configChanged, this, &AppController::presetsChanged);
  connect(this, &AppController::currentSourceChanged, this, &AppController::presetsChanged);

  config_ = AppConfig::load(&configError_);
  applyConfig();
}

void AppController::closeApp() {
  qCInfo(lcApp) << "closing";
  QCoreApplication::exit(0);
}

AppController::~AppController() {
  if (import_) {
    import_->wait();
    delete import_;
  }
  // Logged one by one, so that a log shows what was in the way if closing ever takes long.
  finder_.stop();
  engine_->stop();
  qCInfo(lcApp) << "closed: webcam";
  listen_->setOn(false);
  audio_->stop();
  qCInfo(lcApp) << "closed: sound";
  receiver_.stop();
  local_->stop();
  qCInfo(lcApp) << "closed: camera";
}

void AppController::start() {
  qCInfo(lcApp) << "ChapelCast" << version() << "starting";
  engine_->setCamera(&receiver_);
  engine_->start();
  audio_->start();
  started_ = true;
  refreshLocalDevices();
  connectWanted();
  updater_.start();
  setup_.recheck();  // starts the camera search if NDI is there, see onInstalled()
  meterTimer_.start();
  statusTimer_.start();
  emit statusChanged();
}

// Something became available, at startup or because Setup just installed it: use it right away.
void AppController::onInstalled(const QString& id) {
  if (id == QLatin1String("ndi")) finder_.start();
  if (id == QLatin1String("vbcable") && !audio_->usingVbCable()) audio_->start();
  emit statusChanged();
}

// ---- settings ---------------------------------------------------------------------------------

void AppController::applyConfig() {
  // Pictures and videos dropped straight into the Media folder join the library by themselves.
  const bool added = config_.syncWithFolder(AppConfig::mediaFolder());
  const bool adopted = config_.adoptPresets(wantedNdiCamera(), QSettings().value(QStringLiteral("presets/fromZero")).toBool());
  if (added || adopted) saveConfig();
  engine_->setFadeMs(config_.transitionMs);
  engine_->setStandbyText(config_.standbyText);
  sacrament_->apply(config_);

  // Re-arm the watcher (editors often replace the file, which drops the watch).
  if (!watcher_.files().isEmpty()) watcher_.removePaths(watcher_.files());
  if (!watcher_.directories().isEmpty()) watcher_.removePaths(watcher_.directories());
  if (QFileInfo::exists(AppConfig::filePath())) watcher_.addPath(AppConfig::filePath());
  watcher_.addPath(AppConfig::mediaFolder());
  appliedMedia_ = mediaState();

  // The camera was changed? Switch to it.
  connectWanted();
  emit configChanged();
}

// Names, sizes and dates of everything in the Media folder.
QString AppController::mediaState() {
  QString state;
  const QFileInfoList files = QDir(AppConfig::mediaFolder()).entryInfoList(QDir::Files, QDir::Name);
  for (const QFileInfo& f : files)
    state += QStringLiteral("%1/%2/%3;").arg(f.fileName()).arg(f.size()).arg(f.lastModified().toMSecsSinceEpoch());
  return state;
}

void AppController::reloadConfig() {
  QString err;
  AppConfig loaded = AppConfig::load(&err);
  // Our own save, or a change that makes no difference: leave the screens alone.
  if (err.isEmpty() && configError_.isEmpty() && loaded.toBytes() == config_.toBytes() &&
      mediaState() == appliedMedia_) {
    if (!watcher_.files().contains(AppConfig::filePath())) watcher_.addPath(AppConfig::filePath());
    return;
  }
  if (err.isEmpty()) {
    config_ = loaded;
    configError_.clear();
  } else {
    // A typo while editing must not wipe the presets or the sacrament choice mid-meeting.
    configError_ = err + QStringLiteral(" \u2013 still using the last good settings.");
  }
  applyConfig();
}

bool AppController::saveConfig() {
  if (!configError_.isEmpty()) {
    // Never overwrite a settings file we couldn't read: someone's edits would be lost.
    qCWarning(lcApp) << "not saving settings while the file has a problem:" << configError_;
    return false;
  }
  QString err;
  if (!config_.save(&err)) {
    qCWarning(lcApp) << "could not save settings:" << err;
    return false;
  }
  return true;
}

void AppController::resetBrokenSettings() {
  if (configError_.isEmpty()) return;
  const QString path = AppConfig::filePath();
  const QString backup = MediaImport::freeName(AppConfig::folder(), QStringLiteral("chapelcast-config broken.json"));
  if (QFile::exists(path) && !QFile::rename(path, QDir(AppConfig::folder()).filePath(backup))) return;
  configError_.clear();
  saveConfig();  // what we are running with: the last good settings, or the defaults
  applyConfig();
}

bool AppController::saveSettings(const QVariantMap& v) {
  AppConfig c = config_;
  c.wardName = v.value(QStringLiteral("wardName"), c.wardName).toString().trimmed();
  c.buildingName = v.value(QStringLiteral("buildingName"), c.buildingName).toString().trimmed();
  if (v.contains(QStringLiteral("zoomLink"))) c.zoomLink = AppConfig::findZoomLink(v.value(QStringLiteral("zoomLink")).toString());
  c.sacramentText = v.value(QStringLiteral("sacramentText"), c.sacramentText).toString().trimmed();
  c.standbyText = v.value(QStringLiteral("standbyText"), c.standbyText).toString().trimmed();
  c.slideSeconds = qBound(3, v.value(QStringLiteral("slideSeconds"), c.slideSeconds).toInt(), 600);
  c.transitionMs = qBound(0, v.value(QStringLiteral("fadeMs"), c.transitionMs).toInt(), 3000);
  const QVariantMap cameras = v.value(QStringLiteral("cameras")).toMap();
  for (auto it = cameras.begin(); it != cameras.end(); ++it) {
    const QVariantMap edited = it.value().toMap();
    CameraSetup setup = c.cameraSetup(it.key());
    setup.presets.clear();
    const QVariantList list = edited.value(QStringLiteral("presets")).toList();
    for (const QVariant& p : list) {
      const QVariantMap m = p.toMap();
      const QString label = m.value(QStringLiteral("label")).toString().trimmed();
      if (!label.isEmpty() && setup.presets.size() < AppConfig::kMaxPresets)
        setup.presets.append({label, qBound(0, m.value(QStringLiteral("number")).toInt(), 99)});
    }
    setup.fromZero = edited.value(QStringLiteral("fromZero")).toBool();
    setup.always = edited.value(QStringLiteral("always")).toBool();
    c.cameraSetups.insert(it.key(), setup);
  }
  const AppConfig before = config_;
  config_ = c;
  if (!saveConfig()) {
    config_ = before;
    return false;
  }
  applyConfig();
  return true;
}

QString AppController::wantedNdiCamera() const {
  if (!config_.cameraNdiName.isEmpty()) return config_.cameraNdiName;
  return QSettings().value(QStringLiteral("camera/lastSource")).toString();
}

namespace {
QVariantList toList(const QList<PresetConfig>& presets) {
  QVariantList list;
  for (const auto& p : presets) list.append(QVariantMap{{"label", p.label}, {"number", p.number}});
  return list;
}
}  // namespace

QString AppController::presetCamera() const {
  if (config_.localCamera) return {};
  const QString connected = receiver_.sourceName();
  return connected.isEmpty() ? wantedNdiCamera() : connected;
}

QVariantList AppController::presets() const {
  const QString camera = presetCamera();
  if (camera.isEmpty()) return {};
  const CameraSetup setup = config_.cameraSetup(camera);
  return setup.showPresets() ? toList(setup.presets) : QVariantList();
}

QVariantMap AppController::cameraSetup(const QString& ndiName) const {
  const CameraSetup setup = config_.cameraSetup(ndiName);
  return {{"presets", toList(setup.presets)}, {"fromZero", setup.fromZero}, {"always", setup.always}, {"canMove", setup.canMove}};
}

// A camera says that it can be steered a moment after connecting. Remembered, so the buttons are there
// at once next time and don't come and go with the network.
void AppController::rememberSteering() {
  const QString camera = receiver_.sourceName();
  if (camera.isEmpty() || !receiver_.ptzSupported() || config_.cameraSetup(camera).canMove) return;
  CameraSetup setup = config_.cameraSetup(camera);
  setup.canMove = true;
  config_.cameraSetups.insert(camera, setup);
  saveConfig();
  emit presetsChanged();
}

// ---- sacrament screen library -----------------------------------------------------------------

QVariantList AppController::library() const {
  QVariantList list;
  const QDir media(AppConfig::mediaFolder());
  for (const auto& m : config_.library) {
    const QFileInfo fi(media.filePath(m.file));
    QUrl url = QUrl::fromLocalFile(fi.absoluteFilePath());
    // An edited screen keeps its file name: make the thumbnail refresh.
    url.setQuery(QString::number(fi.lastModified().toMSecsSinceEpoch()));
    list.append(QVariantMap{{"id", m.id},
                            {"title", m.title},
                            {"url", url},
                            {"video", m.video},
                            {"present", fi.exists()},
                            {"hasText", m.hasText},
                            {"design", !m.design.isEmpty()}});
  }
  return list;
}

void AppController::addFiles(const QList<QUrl>& files) {
  if (import_) return;
  QStringList paths;
  for (const QUrl& u : files)
    if (u.isLocalFile()) paths << u.toLocalFile();
  if (paths.isEmpty()) return;
  auto result = std::make_shared<MediaImport::Result>();
  const QString folder = AppConfig::mediaFolder();
  import_ = QThread::create([result, folder, paths] { *result = MediaImport::copyInto(folder, paths); });
  connect(import_, &QThread::finished, this, [this, result] {
    import_->deleteLater();
    import_ = nullptr;
    applyConfig();  // picks the new files up from the folder
    QStringList ids;
    for (const QString& file : result->files)
      for (const auto& m : config_.library)
        if (m.file.compare(file, Qt::CaseInsensitive) == 0) ids << m.id;
    qCInfo(lcApp) << "added" << result->files.size() << "file(s)" << result->problems;
    emit importingChanged();
    emit filesAdded(ids, result->problems.join(QLatin1Char('\n')));
  });
  import_->start();
  emit importingChanged();
}

bool AppController::useItems(const QStringList& orderedIds) {
  const QStringList before = config_.chosen;
  config_.chosen = config_.validChoice(orderedIds);
  if (!saveConfig()) {
    config_.chosen = before;
    return false;
  }
  qCInfo(lcApp) << "sacrament screen chosen:" << config_.chosen;
  applyConfig();
  return true;
}

bool AppController::setHasText(const QString& id, bool hasText) {
  MediaItem* m = config_.item(id);
  if (!m || m->video) return false;
  if (m->hasText == hasText) return true;
  m->hasText = hasText;
  if (!saveConfig()) {
    m->hasText = !hasText;
    return false;
  }
  applyConfig();
  return true;
}

bool AppController::renameItem(const QString& id, const QString& title) {
  MediaItem* m = config_.item(id);
  if (!m || title.trimmed().isEmpty()) return false;
  const QString before = m->title;
  m->title = title.trimmed();
  if (!saveConfig()) {
    m->title = before;
    return false;
  }
  applyConfig();
  return true;
}

bool AppController::removeItem(const QString& id) {
  const MediaItem* found = config_.item(id);
  if (!found || !configError_.isEmpty()) return false;
  const MediaItem m = *found;
  const QString path = QDir(AppConfig::mediaFolder()).filePath(m.file);
  config_.chosen.removeAll(id);
  sacrament_->apply(config_);  // lets go of a video first: Windows won't delete an open file
  if (QFileInfo::exists(path) && !QFile::moveToTrash(path)) {
    qCWarning(lcApp) << "could not remove" << path;
    reloadConfig();
    return false;
  }
  if (!m.design.isEmpty()) QFile::remove(QDir(AppConfig::designsFolder()).filePath(m.design + QStringLiteral(".json")));
  config_.library.removeIf([&](const MediaItem& x) { return x.id == id; });
  saveConfig();
  applyConfig();
  return true;
}

// ---- screen builder ---------------------------------------------------------------------------

QVariantMap AppController::newDesign() const { return DesignRenderer::defaultDesign(config_.sacramentText); }
QVariantMap AppController::newLayer(const QString& text) const { return DesignRenderer::defaultLayer(text); }

bool AppController::canOpenPicture(const QString& path) const {
  QImageReader r(path);
  return r.canRead();
}

QVariantMap AppController::designFor(const QString& id) const {
  const MediaItem* m = config_.item(id);
  if (!m || m->video) return newDesign();
  const QDir designs(AppConfig::designsFolder());
  if (!m->design.isEmpty()) {
    QFile f(designs.filePath(m->design + QStringLiteral(".json")));
    if (f.open(QIODevice::ReadOnly)) {
      QVariantMap d = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
      const QString photo = QFileInfo(d.value(QStringLiteral("background")).toString()).fileName();
      if (!photo.isEmpty()) d.insert(QStringLiteral("background"), designs.filePath(photo));
      if (d.contains(QStringLiteral("layers"))) return d;
    }
  }
  // An ordinary picture (or one whose design file is gone): add words on top of it.
  QVariantMap d = newDesign();
  d.insert(QStringLiteral("background"), QDir(AppConfig::mediaFolder()).filePath(m->file));
  return d;
}

QString AppController::saveDesign(const QString& id, const QString& title, const QVariantMap& design) {
  if (!configError_.isEmpty()) return {};
  const QDir media(AppConfig::mediaFolder());
  const QDir designs(AppConfig::designsFolder());
  QDir().mkpath(designs.path());

  const QImage image = DesignRenderer::render(design, QSize(chapelcast::kOutputWidth, chapelcast::kOutputHeight));
  if (image.isNull()) return {};

  // Editing one of our screens replaces it; adding words to an ordinary picture makes a new one.
  MediaItem* existing = config_.item(id);
  if (existing && existing->design.isEmpty()) existing = nullptr;
  MediaItem m = existing ? *existing : MediaItem{};
  const QString name = title.trimmed().isEmpty() ? config_.sacramentText : title.trimmed();
  if (!existing) {
    m.id = AppConfig::newId();
    m.design = m.id;
    m.hasText = true;
    QString safe = name;
    static const QRegularExpression bad(QStringLiteral("[^\\w \\-()]"), QRegularExpression::UseUnicodePropertiesOption);
    safe = safe.replace(bad, QString()).simplified().left(60);
    m.file = MediaImport::freeName(media.path(), (safe.isEmpty() ? QStringLiteral("Screen") : safe) + QStringLiteral(".png"));
  }
  m.title = name;

  // Keep our own copy of the photo so the screen can still be edited when the original moves.
  QVariantMap stored = design;
  const QString photo = design.value(QStringLiteral("background")).toString();
  if (!photo.isEmpty()) {
    const QFileInfo fi(photo);
    QString photoName = fi.fileName();
    if (fi.isFile() && QFileInfo(fi.absolutePath()) != QFileInfo(designs.absolutePath())) {
      photoName = MediaImport::freeName(designs.path(), photoName);
      if (!QFile::copy(photo, designs.filePath(photoName))) return {};
    }
    stored.insert(QStringLiteral("background"), photoName);
  }
  QSaveFile json(designs.filePath(m.design + QStringLiteral(".json")));
  if (!json.open(QIODevice::WriteOnly)) return {};
  json.write(QJsonDocument(QJsonObject::fromVariantMap(stored)).toJson());
  QSaveFile png(media.filePath(m.file));
  if (!png.open(QIODevice::WriteOnly) || !image.convertToFormat(QImage::Format_RGB888).save(&png, "PNG", 60)) return {};
  if (!json.commit() || !png.commit()) return {};

  if (existing)
    *existing = m;
  else
    config_.library.append(m);
  if (!saveConfig()) return {};
  applyConfig();
  qCInfo(lcApp) << "saved screen" << m.title << "as" << m.file;
  return m.id;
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
  const CameraSetup setup = config_.cameraSetup(presetCamera());
  if (index < 0 || index >= setup.presets.size()) return -1;
  return qBound(0, setup.presets[index].number - (setup.fromZero ? 1 : 0), 99);
}

bool AppController::recallPreset(int index) {
  const int n = presetSendNumber(index);
  if (n < 0) return false;
  qCInfo(lcApp) << "operator: preset" << config_.cameraSetup(presetCamera()).presets[index].label << "-> NDI preset" << n;
  return receiver_.recallPreset(n);
}

// ---- choosing the camera ------------------------------------------------------------------------

namespace {
const QString kNdiKey = QStringLiteral("ndi:");
const QString kLocalKey = QStringLiteral("local:");
}  // namespace

QVariantList AppController::cameras() const {
  QVariantList list;
  for (const QString& name : sources_)
    list.append(QVariantMap{{"key", kNdiKey + name}, {"name", name + QStringLiteral(" (NDI)")}, {"local", false}});
  for (const LocalDevice& d : localCameras_)
    list.append(QVariantMap{{"key", kLocalKey + d.id}, {"name", d.name}, {"local", true}});
  return list;
}

QString AppController::currentCamera() const {
  if (local_->running()) {
    // The id changes when the camera moves to another USB port, so look it up as it is now.
    const int i = DeviceChoice::find(localCameras_, config_.localCameraId, config_.localCameraName);
    return i < 0 ? QString() : kLocalKey + localCameras_[i].id;
  }
  const QString name = receiver_.sourceName();
  return name.isEmpty() ? QString() : kNdiKey + name;
}

QVariantList AppController::sounds() const {
  QVariantList list{QVariantMap{{"key", AppConfig::kNoSound}, {"name", "No sound"}}};
  for (const LocalDevice& d : microphones_) list.append(QVariantMap{{"key", d.id}, {"name", d.name}});
  return list;
}

QString AppController::currentSound() const {
  if (config_.soundId == QLatin1String(AppConfig::kNoSound)) return config_.soundId;
  const int i = DeviceChoice::find(microphones_, config_.soundId, config_.soundName);
  return i < 0 ? QString() : microphones_[i].id;
}

QString AppController::soundStatus() const {
  if (!config_.localCamera) return QStringLiteral("From the NDI camera");
  if (config_.soundId.isEmpty()) return QStringLiteral("Not chosen yet, so Zoom hears nothing from the chapel");
  if (config_.soundId == QLatin1String(AppConfig::kNoSound)) return QStringLiteral("Off: this camera is shown without sound");
  if (local_->hearing()) return QStringLiteral("Sound is coming in from %1").arg(config_.soundName);
  return QStringLiteral("Waiting for %1 \u2026 Is it plugged in, and may apps use the microphone (Windows Settings, Privacy)?").arg(config_.soundName);
}

bool AppController::soundOk() const {
  return !config_.localCamera || config_.soundId == QLatin1String(AppConfig::kNoSound) || local_->hearing();
}

void AppController::refreshLocalDevices() {
  const QList<LocalDevice> cams = LocalCamera::cameras();
  const QList<LocalDevice> mics = LocalCamera::microphones();
  const QList<LocalDevice> outs = LocalListen::speakers();
  if (cams == localCameras_ && mics == microphones_ && outs == speakers_) return;
  const bool camsChanged = cams != localCameras_;
  localCameras_ = cams;
  microphones_ = mics;
  speakers_ = outs;
  if (camsChanged) {
    QStringList names;
    for (const LocalDevice& d : cams) names << d.name;
    qCInfo(lcApp) << "cameras on this computer:" << names;
  }
  emit sourcesChanged();
  emit currentSourceChanged();
  emit listenChanged();
}

QVariantList AppController::speakers() const {
  QVariantList list{QVariantMap{{"key", ""}, {"name", "Windows default"}}};
  for (const LocalDevice& d : speakers_) list.append(QVariantMap{{"key", d.id}, {"name", d.name}});
  return list;
}

QString AppController::currentSpeaker() const {
  const int i = DeviceChoice::find(speakers_, listen_->device().id, listen_->device().name);
  return i < 0 ? listen_->device().id : speakers_[i].id;
}

void AppController::chooseSpeaker(const QString& key) {
  LocalDevice device;
  for (const LocalDevice& d : std::as_const(speakers_))
    if (d.id == key) device = d;
  QSettings saved;
  saved.setValue(QStringLiteral("listen/id"), device.id);
  saved.setValue(QStringLiteral("listen/name"), device.name);
  listen_->setDevice(device);
}

void AppController::chooseCamera(const QString& key) {
  if (key.startsWith(kNdiKey)) {
    config_.localCamera = false;
    config_.cameraNdiName = key.mid(kNdiKey.size());
    config_.adoptPresets(config_.cameraNdiName, QSettings().value(QStringLiteral("presets/fromZero")).toBool());
    saveConfig();
    connectWanted();
    return;
  }
  if (!key.startsWith(kLocalKey)) return;
  const QString id = key.mid(kLocalKey.size());
  for (const LocalDevice& d : std::as_const(localCameras_)) {
    if (d.id != id) continue;
    if (d.name != config_.localCameraName || !config_.localCamera) {
      // A different camera: use the sound that belongs to it, if that's certain. Otherwise ask.
      const int mic = DeviceChoice::soundFor(d.name, microphones_);
      config_.soundId = mic < 0 ? QString() : microphones_[mic].id;
      config_.soundName = mic < 0 ? QString() : microphones_[mic].name;
    }
    config_.localCamera = true;
    config_.localCameraId = d.id;
    config_.localCameraName = d.name;
    saveConfig();
    connectLocal();
    return;
  }
}

void AppController::chooseSound(const QString& key) {
  config_.soundId = key;
  config_.soundName.clear();
  for (const LocalDevice& d : std::as_const(microphones_))
    if (d.id == key) config_.soundName = d.name;
  saveConfig();
  if (local_->running())
    local_->setMicrophone(config_.soundName.isEmpty() ? LocalDevice{} : LocalDevice{config_.soundId, config_.soundName});
  emit currentSourceChanged();
  emit statusChanged();
}

void AppController::connectWanted() {
  setup_.setNdiNeeded(!config_.localCamera);
  if (!started_) return;
  if (config_.localCamera) {
    if (!local_->running() || local_->cameraName() != config_.localCameraName) connectLocal();
    return;
  }
  if (local_->running()) {
    local_->stop();
    engine_->setCamera(&receiver_);
    emit currentSourceChanged();
    emit statusChanged();
  }
  const QString want = wantedNdiCamera();
  if (!want.isEmpty() && want != receiver_.sourceName() && sources_.contains(want)) connectNdi(want);
}

void AppController::connectNdi(const QString& name) {
  if (receiver_.start(name)) {
    QSettings().setValue(QStringLiteral("camera/lastSource"), name);
    if (config_.cameraNdiName != name) {
      config_.cameraNdiName = name;
      config_.adoptPresets(name, QSettings().value(QStringLiteral("presets/fromZero")).toBool());
      saveConfig();
    }
  }
  emit currentSourceChanged();
  emit statusChanged();
}

void AppController::connectLocal() {
  receiver_.stop();  // first: only one camera may write to the sound buffer
  setup_.setNdiNeeded(false);
  qCInfo(lcApp) << "using" << config_.localCameraName << "with sound from" << (config_.soundName.isEmpty() ? QStringLiteral("nothing") : config_.soundName);
  local_->start({config_.localCameraId, config_.localCameraName});
  if (!config_.soundName.isEmpty()) local_->setMicrophone({config_.soundId, config_.soundName});
  engine_->setCamera(local_);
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
  if (cameraReceiving()) return QStringLiteral("Camera connected");
  if (local_->running()) {
    if (DeviceChoice::find(localCameras_, config_.localCameraId, config_.localCameraName) < 0)
      return QStringLiteral("%1 isn\u2019t plugged in").arg(config_.localCameraName);
    return QStringLiteral("Waiting for %1 \u2026 If this lasts, check that no other program is using it, and that Windows Settings, Privacy, Camera allows desktop apps.")
        .arg(config_.localCameraName);
  }
  const QString src = receiver_.sourceName();
  if (!src.isEmpty()) return QStringLiteral("Waiting for %1 \u2026").arg(src);
  const QString want = wantedNdiCamera();
  return want.isEmpty() ? QStringLiteral("No camera chosen yet") : QStringLiteral("Looking for %1 \u2026").arg(want);
}

QString AppController::logFolder() const {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("logs"));
}

QString AppController::version() const { return QCoreApplication::applicationVersion(); }

void AppController::openMediaFolder() { QDesktopServices::openUrl(QUrl::fromLocalFile(AppConfig::mediaFolder())); }
bool AppController::startZoom() {
  if (config_.zoomLink.isEmpty()) return false;
  // Through the browser, which hands it to Zoom: the way Zoom supports. The link may hold the passcode,
  // so it stays out of the log.
  const bool ok = QDesktopServices::openUrl(QUrl(config_.zoomLink));
  qCInfo(lcApp) << "operator: Start Zoom" << (ok ? "- opened the link" : "- the link could not be opened");
  return ok;
}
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
