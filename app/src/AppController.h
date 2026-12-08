#pragma once
// Glue between the engine pieces and the QML screens (volunteer screen + Status window).

#include "AudioOutput.h"
#include "Config.h"
#include "NdiFinder.h"
#include "NdiReceiver.h"
#include "OutputEngine.h"
#include "PreviewItem.h"
#include "SacramentSource.h"

#include <chapelcast/Mixer.h>

#include <QFileSystemWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>

class AppController : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Provided by the application")

  // Settings (from the STS; local file until the server exists)
  Q_PROPERTY(QString wardName READ wardName NOTIFY configChanged)
  Q_PROPERTY(QString buildingName READ buildingName NOTIFY configChanged)
  Q_PROPERTY(QVariantList presets READ presets NOTIFY configChanged)  // [{label, number}]
  Q_PROPERTY(QString configError READ configError NOTIFY configChanged)
  Q_PROPERTY(QString configPath READ configPath CONSTANT)
  Q_PROPERTY(QString mediaFolder READ mediaFolder CONSTANT)

  // On air
  Q_PROPERTY(QString onAir READ onAir NOTIFY liveChanged)          // "camera" | "sacrament" | "standby"
  Q_PROPERTY(QString requested READ requested NOTIFY liveChanged)  // "camera" | "sacrament"
  Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
  Q_PROPERTY(double audioLevel READ audioLevel NOTIFY audioLevelChanged)

  // Sacrament screen
  Q_PROPERTY(QString sacramentSummary READ sacramentSummary NOTIFY sacramentChanged)
  Q_PROPERTY(QString sacramentWarning READ sacramentWarning NOTIFY sacramentChanged)
  Q_PROPERTY(QString choiceType READ choiceType NOTIFY configChanged)       // "images" | "video"
  Q_PROPERTY(QVariantList libraryImages READ libraryImages NOTIFY configChanged)
  Q_PROPERTY(QVariantList libraryVideos READ libraryVideos NOTIFY configChanged)
  Q_PROPERTY(QStringList libraryImageOrder READ libraryImageOrder NOTIFY configChanged)  // stake's order
  Q_PROPERTY(QString sacramentText READ sacramentText NOTIFY configChanged)

  // Camera / status
  Q_PROPERTY(QStringList sources READ sources NOTIFY sourcesChanged)
  Q_PROPERTY(QString currentSource READ currentSource NOTIFY currentSourceChanged)
  Q_PROPERTY(bool cameraReceiving READ cameraReceiving NOTIFY statusChanged)
  Q_PROPERTY(bool ptzSupported READ ptzSupported NOTIFY statusChanged)
  Q_PROPERTY(QString ndiStatus READ ndiStatus NOTIFY statusChanged)
  Q_PROPERTY(QString cameraStatus READ cameraStatus NOTIFY statusChanged)
  Q_PROPERTY(QString vcamStatus READ vcamStatus NOTIFY statusChanged)
  Q_PROPERTY(bool vcamOk READ vcamOk NOTIFY statusChanged)
  Q_PROPERTY(bool zoomConnected READ zoomConnected NOTIFY statusChanged)
  Q_PROPERTY(QString audioStatus READ audioStatus NOTIFY statusChanged)
  Q_PROPERTY(bool vbCableOk READ vbCableOk NOTIFY statusChanged)

  // Status-window tweaks
  Q_PROPERTY(bool presetFromZero READ presetFromZero WRITE setPresetFromZero NOTIFY presetsChanged)
  Q_PROPERTY(int fadeMs READ fadeMs WRITE setFadeMs NOTIFY configChanged)
  Q_PROPERTY(QString logFolder READ logFolder CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)

 public:
  explicit AppController(QObject* parent = nullptr);
  ~AppController() override;

  void start();

  QString wardName() const { return config_.wardName; }
  QString buildingName() const { return config_.buildingName; }
  QVariantList presets() const;
  QString configError() const { return configError_; }
  QString configPath() const { return AppConfig::filePath(); }
  QString mediaFolder() const { return AppConfig::mediaFolder(); }

  QString onAir() const;
  QString requested() const;
  bool muted() const { return muted_; }
  void setMuted(bool muted);
  double audioLevel() const { return audioLevel_; }

  QString sacramentSummary() const { return sacrament_->summary(); }
  QString sacramentWarning() const { return sacrament_->warning(); }
  QString choiceType() const;
  QVariantList libraryImages() const;
  QVariantList libraryVideos() const;
  QStringList libraryImageOrder() const;
  QString sacramentText() const { return config_.sacramentText; }

  QStringList sources() const { return sources_; }
  QString currentSource() const { return receiver_.sourceName(); }
  bool cameraReceiving() const { return receiver_.msSinceLastVideo() < OutputEngine::kCameraLostMs; }
  bool ptzSupported() const { return receiver_.ptzSupported(); }
  QString ndiStatus() const;
  QString cameraStatus() const;
  QString vcamStatus() const { return engine_->cameraStatus(); }
  bool vcamOk() const { return engine_->cameraStatus() == QLatin1String("Ready"); }
  bool zoomConnected() const { return engine_->zoomConnected(); }
  QString audioStatus() const { return audio_->status(); }
  bool vbCableOk() const { return audio_->usingVbCable(); }

  bool presetFromZero() const { return presetFromZero_; }
  void setPresetFromZero(bool fromZero);
  int fadeMs() const { return config_.transitionMs; }
  void setFadeMs(int ms);
  QString logFolder() const;
  QString version() const;

  Q_INVOKABLE void goCamera();
  Q_INVOKABLE void goSacrament();
  Q_INVOKABLE void toggleMute() { setMuted(!muted_); }
  Q_INVOKABLE bool recallPreset(int index);  // index into presets
  Q_INVOKABLE int presetSendNumber(int index) const;

  // Ward's choice of sacrament screen (saved; synced to the server in milestone 4).
  Q_INVOKABLE void chooseVideo(const QString& id);
  Q_INVOKABLE void chooseImages(const QStringList& orderedIds);

  Q_INVOKABLE void connectSource(const QString& name);  // Status window: also saves it as the camera
  Q_INVOKABLE void reloadConfig();
  Q_INVOKABLE void openConfigFile();
  Q_INVOKABLE void openMediaFolder();
  Q_INVOKABLE void openLogFolder();
  Q_INVOKABLE void restartAudio();
  Q_INVOKABLE void attachPreview(PreviewItem* item);
  Q_INVOKABLE void attachCameraPreview(PreviewItem* item);

 signals:
  void configChanged();
  void sourcesChanged();
  void currentSourceChanged();
  void liveChanged();
  void mutedChanged();
  void statusChanged();
  void audioLevelChanged();
  void sacramentChanged();
  void presetsChanged();

 private:
  void applyConfig();
  void saveConfig();
  void onLiveSourceChanged(int source);
  QString wantedCamera() const;

  AppConfig config_;
  QString configError_;
  QFileSystemWatcher watcher_;
  QTimer reloadDebounce_;

  std::shared_ptr<chapelcast::AudioRing> cameraRing_;
  std::shared_ptr<chapelcast::AudioRing> mediaRing_;
  std::shared_ptr<chapelcast::ProgramMixer> mixer_;
  NdiReceiver receiver_;
  NdiFinder finder_;
  SacramentSource* sacrament_;
  OutputEngine* engine_;
  AudioOutput* audio_;
  QTimer meterTimer_;
  QTimer statusTimer_;
  QStringList sources_;
  chapelcast::LiveSource onAir_ = chapelcast::LiveSource::StandBy;
  bool muted_ = false;
  double audioLevel_ = 0.0;
  bool presetFromZero_ = false;
};
