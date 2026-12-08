#pragma once
// Glue between the engine pieces and the QML screen.

#include "AudioOutput.h"
#include "MediaSource.h"
#include "NdiFinder.h"
#include "NdiReceiver.h"
#include "OutputEngine.h"
#include "PreviewItem.h"

#include <chapelcast/Mixer.h>

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <memory>

class AppController : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Provided by the application")

  Q_PROPERTY(QStringList sources READ sources NOTIFY sourcesChanged)
  Q_PROPERTY(QString currentSource READ currentSource NOTIFY currentSourceChanged)
  // "camera", "sacrament" or "standby": what is (fading) on air.
  Q_PROPERTY(QString onAir READ onAir NOTIFY liveChanged)
  // What the operator asked for: "camera" or "sacrament".
  Q_PROPERTY(QString requested READ requested NOTIFY liveChanged)
  Q_PROPERTY(bool cameraLive READ cameraLive NOTIFY liveChanged)
  Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
  Q_PROPERTY(bool ptzSupported READ ptzSupported NOTIFY statusChanged)
  Q_PROPERTY(double audioLevel READ audioLevel NOTIFY audioLevelChanged)
  Q_PROPERTY(QString ndiStatus READ ndiStatus NOTIFY statusChanged)
  Q_PROPERTY(QString cameraStatus READ cameraStatus NOTIFY statusChanged)
  Q_PROPERTY(QString vcamStatus READ vcamStatus NOTIFY statusChanged)
  Q_PROPERTY(QString zoomStatus READ zoomStatus NOTIFY statusChanged)
  Q_PROPERTY(QString audioStatus READ audioStatus NOTIFY statusChanged)
  Q_PROPERTY(bool vbCableOk READ vbCableOk NOTIFY statusChanged)
  Q_PROPERTY(QString sacramentFile READ sacramentFile WRITE setSacramentFile NOTIFY sacramentChanged)
  Q_PROPERTY(QString sacramentStatus READ sacramentStatus NOTIFY sacramentChanged)
  Q_PROPERTY(int presetFirst READ presetFirst WRITE setPresetFirst NOTIFY presetsChanged)
  Q_PROPERTY(bool presetFromZero READ presetFromZero WRITE setPresetFromZero NOTIFY presetsChanged)
  Q_PROPERTY(int fadeMs READ fadeMs WRITE setFadeMs NOTIFY fadeChanged)
  Q_PROPERTY(QString logFolder READ logFolder CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)

 public:
  explicit AppController(QObject* parent = nullptr);
  ~AppController() override;

  void start();

  QStringList sources() const { return sources_; }
  QString currentSource() const { return receiver_.sourceName(); }
  QString onAir() const;
  QString requested() const;
  bool cameraLive() const { return onAir_ == chapelcast::LiveSource::Camera; }
  bool muted() const { return muted_; }
  void setMuted(bool muted);
  bool ptzSupported() const { return receiver_.ptzSupported(); }
  double audioLevel() const { return audioLevel_; }
  QString ndiStatus() const;
  QString cameraStatus() const;
  QString vcamStatus() const { return engine_->cameraStatus(); }
  QString zoomStatus() const;
  QString audioStatus() const { return audio_->status(); }
  bool vbCableOk() const { return audio_->usingVbCable(); }
  QString sacramentFile() const { return media_->file(); }
  void setSacramentFile(const QString& path);
  QString sacramentStatus() const { return media_->status(); }
  int presetFirst() const { return presetFirst_; }
  void setPresetFirst(int first);
  bool presetFromZero() const { return presetFromZero_; }
  void setPresetFromZero(bool fromZero);
  int fadeMs() const { return fadeMs_; }
  void setFadeMs(int ms);
  QString logFolder() const;
  QString version() const;

  Q_INVOKABLE void connectSource(const QString& name);
  Q_INVOKABLE void goCamera();
  Q_INVOKABLE void goSacrament();
  Q_INVOKABLE void toggleMute() { setMuted(!muted_); }
  // Preset button `index` 0..8; the number sent depends on presetFirst / presetFromZero.
  Q_INVOKABLE int presetNumber(int index) const;
  Q_INVOKABLE bool recallPresetButton(int index);
  Q_INVOKABLE void setSacramentFileUrl(const QUrl& url);
  Q_INVOKABLE void attachPreview(PreviewItem* item);
  Q_INVOKABLE void attachCameraPreview(PreviewItem* item);
  Q_INVOKABLE void openLogFolder();
  Q_INVOKABLE void restartAudio();

 signals:
  void sourcesChanged();
  void currentSourceChanged();
  void liveChanged();
  void mutedChanged();
  void statusChanged();
  void audioLevelChanged();
  void sacramentChanged();
  void presetsChanged();
  void fadeChanged();

 private:
  void onLiveSourceChanged(int source);

  std::shared_ptr<chapelcast::AudioRing> cameraRing_;
  std::shared_ptr<chapelcast::AudioRing> mediaRing_;
  std::shared_ptr<chapelcast::ProgramMixer> mixer_;
  NdiReceiver receiver_;
  NdiFinder finder_;
  MediaSource* media_;
  OutputEngine* engine_;
  AudioOutput* audio_;
  QTimer meterTimer_;
  QTimer statusTimer_;
  QStringList sources_;
  QString lastSource_;
  chapelcast::LiveSource onAir_ = chapelcast::LiveSource::StandBy;
  bool muted_ = false;
  double audioLevel_ = 0.0;
  int presetFirst_ = 1;
  bool presetFromZero_ = false;
  int fadeMs_ = 750;
};
