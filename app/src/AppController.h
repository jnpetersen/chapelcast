#pragma once
// Glue between the engine pieces and the QML screens.

#include "AudioOutput.h"
#include "Config.h"
#include "LocalCamera.h"
#include "LocalListen.h"
#include "NdiFinder.h"
#include "NdiReceiver.h"
#include "OutputEngine.h"
#include "Prereqs.h"
#include "PreviewItem.h"
#include "SacramentSource.h"
#include "Updater.h"

#include <chapelcast/Mixer.h>

#include <QFileSystemWatcher>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

class AppController : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Provided by the application")

  Q_PROPERTY(Prereqs* setup READ setup CONSTANT)
  Q_PROPERTY(Updater* updates READ updates CONSTANT)

  // Settings (one file on this computer)
  Q_PROPERTY(QString wardName READ wardName NOTIFY configChanged)
  Q_PROPERTY(QString buildingName READ buildingName NOTIFY configChanged)
  Q_PROPERTY(QString zoomLink READ zoomLink NOTIFY configChanged)
  // The preset buttons of the camera in use: [{label, number}], empty if it can't be steered.
  Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)
  Q_PROPERTY(QString presetCamera READ presetCamera NOTIFY presetsChanged)  // NDI name, "" for a local camera
  Q_PROPERTY(QString sacramentText READ sacramentText NOTIFY configChanged)
  Q_PROPERTY(QString standbyText READ standbyText NOTIFY configChanged)
  Q_PROPERTY(int slideSeconds READ slideSeconds NOTIFY configChanged)
  Q_PROPERTY(int fadeMs READ fadeMs NOTIFY configChanged)
  Q_PROPERTY(QString configError READ configError NOTIFY configChanged)
  Q_PROPERTY(QString configPath READ configPath CONSTANT)

  // On air
  Q_PROPERTY(QString onAir READ onAir NOTIFY liveChanged)          // "camera" | "sacrament" | "standby"
  Q_PROPERTY(QString requested READ requested NOTIFY liveChanged)  // "camera" | "sacrament"
  Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
  Q_PROPERTY(double audioLevel READ audioLevel NOTIFY audioLevelChanged)

  // Chapel sound on this computer's own speakers; never changes what Zoom hears. Off at every start.
  Q_PROPERTY(bool listening READ listening NOTIFY listenChanged)
  Q_PROPERTY(QString listenProblem READ listenProblem NOTIFY listenChanged)
  Q_PROPERTY(QVariantList speakers READ speakers NOTIFY sourcesChanged)  // [{key, name}], first the default
  Q_PROPERTY(QString currentSpeaker READ currentSpeaker NOTIFY listenChanged)

  // Sacrament screen
  Q_PROPERTY(QString sacramentSummary READ sacramentSummary NOTIFY sacramentChanged)
  Q_PROPERTY(QString sacramentWarning READ sacramentWarning NOTIFY sacramentChanged)
  // [{id, title, url, video, present, hasText, design, chosen}] and the chosen ids in order
  Q_PROPERTY(QVariantList library READ library NOTIFY configChanged)
  Q_PROPERTY(QStringList chosen READ chosen NOTIFY configChanged)
  Q_PROPERTY(bool importing READ importing NOTIFY importingChanged)

  // Camera / status
  // [{key, name, local}]: NDI cameras on the network and cameras connected to this computer
  Q_PROPERTY(QVariantList cameras READ cameras NOTIFY sourcesChanged)
  Q_PROPERTY(QString currentCamera READ currentCamera NOTIFY currentSourceChanged)  // a key, or ""
  Q_PROPERTY(QString currentSource READ currentSource NOTIFY currentSourceChanged)  // its name, or ""
  Q_PROPERTY(bool cameraIsLocal READ cameraIsLocal NOTIFY currentSourceChanged)
  // Sound for local cameras (NDI cameras bring their own): [{key, name}], first "No sound"
  Q_PROPERTY(QVariantList sounds READ sounds NOTIFY sourcesChanged)
  Q_PROPERTY(QString currentSound READ currentSound NOTIFY currentSourceChanged)  // "" = not chosen yet
  Q_PROPERTY(QString soundStatus READ soundStatus NOTIFY statusChanged)
  Q_PROPERTY(bool soundOk READ soundOk NOTIFY statusChanged)
  Q_PROPERTY(bool cameraReceiving READ cameraReceiving NOTIFY statusChanged)
  Q_PROPERTY(bool ptzSupported READ ptzSupported NOTIFY statusChanged)
  Q_PROPERTY(QString ndiStatus READ ndiStatus NOTIFY statusChanged)
  Q_PROPERTY(bool ndiOk READ ndiOk NOTIFY statusChanged)
  Q_PROPERTY(QString cameraStatus READ cameraStatus NOTIFY statusChanged)
  Q_PROPERTY(QString vcamStatus READ vcamStatus NOTIFY statusChanged)
  Q_PROPERTY(bool vcamOk READ vcamOk NOTIFY statusChanged)
  Q_PROPERTY(bool zoomConnected READ zoomConnected NOTIFY statusChanged)
  Q_PROPERTY(QString audioStatus READ audioStatus NOTIFY statusChanged)
  Q_PROPERTY(bool vbCableOk READ vbCableOk NOTIFY statusChanged)

  Q_PROPERTY(QString logFolder READ logFolder CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)

 public:
  explicit AppController(QObject* parent = nullptr);
  ~AppController() override;

  void start();

  Prereqs* setup() { return &setup_; }
  Updater* updates() { return &updater_; }

  QString wardName() const { return config_.wardName; }
  QString buildingName() const { return config_.buildingName; }
  QString zoomLink() const { return config_.zoomLink; }
  QVariantList presets() const;
  QString presetCamera() const;
  QString sacramentText() const { return config_.sacramentText; }
  QString standbyText() const { return config_.standbyText; }
  int slideSeconds() const { return config_.slideSeconds; }
  int fadeMs() const { return config_.transitionMs; }
  QString configError() const { return configError_; }
  QString configPath() const { return AppConfig::filePath(); }

  QString onAir() const;
  QString requested() const;
  bool muted() const { return muted_; }
  void setMuted(bool muted);
  double audioLevel() const { return audioLevel_; }

  bool listening() const { return listen_->on(); }
  QString listenProblem() const { return listen_->problem(); }
  QVariantList speakers() const;
  QString currentSpeaker() const;

  QString sacramentSummary() const { return sacrament_->summary(); }
  QString sacramentWarning() const { return sacrament_->warning(); }
  QVariantList library() const;
  QStringList chosen() const { return config_.chosen; }
  bool importing() const { return import_ != nullptr; }

  QVariantList cameras() const;
  QString currentCamera() const;
  QString currentSource() const { return local_->running() ? local_->cameraName() : receiver_.sourceName(); }
  bool cameraIsLocal() const { return config_.localCamera; }
  QVariantList sounds() const;
  QString currentSound() const;
  QString soundStatus() const;
  bool soundOk() const;
  bool cameraReceiving() const {
    const CameraFeed& feed = local_->running() ? static_cast<const CameraFeed&>(*local_) : receiver_;
    return feed.msSinceLastVideo() < OutputEngine::kCameraLostMs;
  }
  bool ptzSupported() const { return receiver_.ptzSupported(); }
  QString ndiStatus() const;
  bool ndiOk() const { return setup_.isOk(QStringLiteral("ndi")); }
  QString cameraStatus() const;
  QString vcamStatus() const { return vcamOk() ? QStringLiteral("Ready") : engine_->cameraStatus(); }
  bool vcamOk() const { return engine_->cameraOpen() && setup_.isOk(QStringLiteral("camera")); }
  bool zoomConnected() const { return engine_->zoomConnected(); }
  QString audioStatus() const { return audio_->status(); }
  bool vbCableOk() const { return audio_->usingVbCable(); }

  QString logFolder() const;
  QString version() const;

  Q_INVOKABLE void closeApp();  // ends the program, whatever other windows are open

  // Operator
  Q_INVOKABLE void goCamera();
  Q_INVOKABLE void goSacrament();
  Q_INVOKABLE void toggleMute() { setMuted(!muted_); }
  Q_INVOKABLE void setListening(bool on) { listen_->setOn(on); }
  Q_INVOKABLE void chooseSpeaker(const QString& key);
  Q_INVOKABLE bool startZoom();  // opens the ward's webinar in Zoom
  Q_INVOKABLE QString findZoomLink(const QString& text) const { return AppConfig::findZoomLink(text); }
  Q_INVOKABLE bool recallPreset(int index);  // index into presets
  Q_INVOKABLE int presetSendNumber(int index) const;

  // Sacrament screen library. These return false when the settings can't be saved.
  Q_INVOKABLE void addFiles(const QList<QUrl>& files);  // copies them in; then filesAdded()
  Q_INVOKABLE bool useItems(const QStringList& orderedIds);
  Q_INVOKABLE bool setHasText(const QString& id, bool hasText);
  Q_INVOKABLE bool renameItem(const QString& id, const QString& title);
  Q_INVOKABLE bool removeItem(const QString& id);  // the file goes to the Recycle Bin

  // Screen builder (design format: see DesignRenderer.h)
  Q_INVOKABLE QVariantMap newDesign() const;
  Q_INVOKABLE QVariantMap newLayer(const QString& text) const;
  Q_INVOKABLE QVariantMap designFor(const QString& id) const;  // a saved design, or a photo to add words to
  Q_INVOKABLE QString saveDesign(const QString& id, const QString& title, const QVariantMap& design);  // -> id, "" = failed
  Q_INVOKABLE QString localPath(const QUrl& url) const { return url.toLocalFile(); }
  Q_INVOKABLE QUrl fileUrl(const QString& path) const { return QUrl::fromLocalFile(path); }
  Q_INVOKABLE bool canOpenPicture(const QString& path) const;

  // Settings window: {wardName, buildingName, zoomLink, sacramentText, standbyText, slideSeconds, fadeMs,
  //   cameras: {<NDI name>: {presets: [{label, number}], fromZero, always}}}
  Q_INVOKABLE bool saveSettings(const QVariantMap& values);
  Q_INVOKABLE QVariantMap cameraSetup(const QString& ndiName) const;  // same shape as in `cameras`, plus canMove
  Q_INVOKABLE void resetBrokenSettings();  // keeps the unreadable file as a backup

  Q_INVOKABLE void chooseCamera(const QString& key);
  Q_INVOKABLE void chooseSound(const QString& key);
  Q_INVOKABLE void reloadConfig();
  Q_INVOKABLE void openMediaFolder();
  Q_INVOKABLE void openLogFolder();
  Q_INVOKABLE void restartAudio();
  Q_INVOKABLE void attachPreview(PreviewItem* item);
  Q_INVOKABLE void attachCameraPreview(PreviewItem* item);

 signals:
  void configChanged();
  void presetsChanged();
  void showRequested();  // someone opened ChapelCast again
  void sourcesChanged();
  void currentSourceChanged();
  void liveChanged();
  void mutedChanged();
  void statusChanged();
  void audioLevelChanged();
  void listenChanged();
  void sacramentChanged();
  void importingChanged();
  void filesAdded(const QStringList& ids, const QString& problems);

 private:
  void applyConfig();
  bool saveConfig();
  static QString mediaState();
  void onLiveSourceChanged(int source);
  void onInstalled(const QString& id);
  QString wantedNdiCamera() const;
  void connectWanted();  // makes the running camera match the settings
  void connectNdi(const QString& name);
  void connectLocal();
  void refreshLocalDevices();
  void rememberSteering();

  AppConfig config_;
  QString configError_;
  QFileSystemWatcher watcher_;
  QTimer reloadDebounce_;
  QString appliedMedia_;
  QThread* import_ = nullptr;

  std::shared_ptr<chapelcast::AudioRing> cameraRing_;
  std::shared_ptr<chapelcast::AudioRing> mediaRing_;
  std::shared_ptr<chapelcast::ProgramMixer> mixer_;
  NdiReceiver receiver_;
  LocalCamera* local_;
  NdiFinder finder_;
  SacramentSource* sacrament_;
  OutputEngine* engine_;
  AudioOutput* audio_;
  LocalListen* listen_;
  Prereqs setup_;
  Updater updater_;
  QTimer meterTimer_;
  QTimer statusTimer_;
  QStringList sources_;  // NDI cameras on the network
  QList<LocalDevice> localCameras_;
  QList<LocalDevice> microphones_;
  QList<LocalDevice> speakers_;
  bool started_ = false;
  int ticks_ = 0;
  chapelcast::LiveSource onAir_ = chapelcast::LiveSource::StandBy;
  bool muted_ = false;
  double audioLevel_ = 0.0;
};
