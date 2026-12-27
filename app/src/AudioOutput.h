#pragma once
// Plays the program audio (from ProgramMixer) into VB-CABLE ("CABLE Input"), which Zoom picks up
// as the microphone "CABLE Output".

#include <chapelcast/Mixer.h>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QIODevice>
#include <QObject>
#include <QString>

#include <atomic>
#include <memory>
#include <vector>

class QAudioSink;

// Pull-mode device the sound card reads from. Never runs dry: the mixer fills gaps with silence.
class ProgramAudioDevice : public QIODevice {
 public:
  ProgramAudioDevice(std::shared_ptr<chapelcast::ProgramMixer> mixer, QAudioFormat::SampleFormat format);

 protected:
  qint64 readData(char* data, qint64 maxlen) override;
  qint64 writeData(const char*, qint64) override { return -1; }
  qint64 bytesAvailable() const override { return 4096 + QIODevice::bytesAvailable(); }
  bool isSequential() const override { return true; }

 private:
  std::shared_ptr<chapelcast::ProgramMixer> mixer_;
  QAudioFormat::SampleFormat format_;
  std::vector<float> scratch_;
};

class AudioOutput : public QObject {
  Q_OBJECT
 public:
  explicit AudioOutput(std::shared_ptr<chapelcast::ProgramMixer> mixer, QObject* parent = nullptr);
  ~AudioOutput() override;

  // Opens "CABLE Input". Without it there is no sound output at all (never the speakers).
  void start();
  void stop();

  float takePeak() { return mixer_->takePeak(); }

  bool usingVbCable() const { return usingVbCable_; }
  QString status() const { return status_; }
  static bool vbCableInstalled();
  static bool vbCableIsDefaultSpeaker();

 private:
  std::shared_ptr<chapelcast::ProgramMixer> mixer_;
  std::unique_ptr<ProgramAudioDevice> device_;
  QAudioSink* sink_ = nullptr;
  bool usingVbCable_ = false;
  QString status_ = QStringLiteral("Not started");
};
