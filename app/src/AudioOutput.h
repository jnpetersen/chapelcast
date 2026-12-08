#pragma once
// Plays the program audio into VB-CABLE ("CABLE Input"), which Zoom picks up as the microphone
// "CABLE Output". Applies the mute and camera-audio gates with short ramps so nothing clicks.

#include <chapelcast/Audio.h>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QIODevice>
#include <QObject>
#include <QString>

#include <atomic>
#include <memory>
#include <vector>

class QAudioSink;

// Pull-mode device the sound card reads from. Never runs dry: underruns are filled with silence.
class ProgramAudioDevice : public QIODevice {
 public:
  ProgramAudioDevice(std::shared_ptr<chapelcast::AudioRing> ring, QAudioFormat::SampleFormat format);

  void setMuted(bool muted) { mutedTarget_ = muted; }
  void setCameraAudioAllowed(bool allowed) { cameraTarget_ = allowed; }
  float takePeak() { return peak_.exchange(0.0f); }

 protected:
  qint64 readData(char* data, qint64 maxlen) override;
  qint64 writeData(const char*, qint64) override { return -1; }
  qint64 bytesAvailable() const override { return 4096 + QIODevice::bytesAvailable(); }
  bool isSequential() const override { return true; }

 private:
  std::shared_ptr<chapelcast::AudioRing> ring_;
  QAudioFormat::SampleFormat format_;
  std::vector<float> scratch_;
  chapelcast::GainRamp mute_{1.0f};
  chapelcast::GainRamp camera_{1.0f};
  std::atomic<bool> mutedTarget_{false};
  std::atomic<bool> cameraTarget_{true};
  std::atomic<float> peak_{0.0f};
};

class AudioOutput : public QObject {
  Q_OBJECT
 public:
  explicit AudioOutput(std::shared_ptr<chapelcast::AudioRing> ring, QObject* parent = nullptr);
  ~AudioOutput() override;

  // Opens "CABLE Input" if present, otherwise the default speakers (handy when testing at home).
  void start();
  void stop();

  void setMuted(bool muted);
  void setCameraAudioAllowed(bool allowed);
  float takePeak();

  bool usingVbCable() const { return usingVbCable_; }
  QString status() const { return status_; }
  static bool vbCableInstalled();

 private:
  std::shared_ptr<chapelcast::AudioRing> ring_;
  std::unique_ptr<ProgramAudioDevice> device_;
  QAudioSink* sink_ = nullptr;
  bool muted_ = false;
  bool cameraAllowed_ = true;
  bool usingVbCable_ = false;
  QString status_ = QStringLiteral("Not started");
};
