#pragma once
// Glue between the engine pieces and the QML screen.

#include "AudioOutput.h"
#include "NdiFinder.h"
#include "NdiReceiver.h"
#include "OutputEngine.h"

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <memory>

#include "PreviewItem.h"

class AppController : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Provided by the application")

  Q_PROPERTY(QStringList sources READ sources NOTIFY sourcesChanged)
  Q_PROPERTY(QString currentSource READ currentSource NOTIFY currentSourceChanged)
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
  Q_PROPERTY(QString logFolder READ logFolder CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)

 public:
  explicit AppController(QObject* parent = nullptr);
  ~AppController() override;

  void start();

  QStringList sources() const { return sources_; }
  QString currentSource() const { return receiver_.sourceName(); }
  bool cameraLive() const { return cameraLive_; }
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
  QString logFolder() const;
  QString version() const;

  Q_INVOKABLE void connectSource(const QString& name);
  Q_INVOKABLE void toggleMute() { setMuted(!muted_); }
  Q_INVOKABLE bool recallPreset(int preset);
  Q_INVOKABLE void attachPreview(PreviewItem* item);
  Q_INVOKABLE void openLogFolder();
  Q_INVOKABLE void restartAudio();

 signals:
  void sourcesChanged();
  void currentSourceChanged();
  void liveChanged();
  void mutedChanged();
  void statusChanged();
  void audioLevelChanged();

 private:
  void onLiveSourceChanged(int source);

  std::shared_ptr<chapelcast::AudioRing> ring_;
  NdiReceiver receiver_;
  NdiFinder finder_;
  OutputEngine* engine_;
  AudioOutput* audio_;
  QTimer meterTimer_;
  QTimer statusTimer_;
  QStringList sources_;
  QString lastSource_;
  bool cameraLive_ = false;
  bool muted_ = false;
  double audioLevel_ = 0.0;
};
