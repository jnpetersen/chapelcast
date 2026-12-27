#pragma once
// A camera connected to this computer: built-in, USB webcam, or an HDMI capture card. Its sound is a
// separate Windows device, chosen by the user, and goes into the same AudioRing an NDI camera uses,
// so every rule about when the camera may be heard applies unchanged.
//
// Lost devices come back by themselves: poll() retries until the picture (or sound) returns.

#include "CameraFeed.h"
#include "DeviceChoice.h"

#include <chapelcast/Audio.h>

#include <QAudioFormat>
#include <QCameraDevice>
#include <QElapsedTimer>
#include <QObject>
#include <QVideoFrame>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

class QAudioDevice;
class QAudioSource;
class QCamera;
class QIODevice;
class QMediaCaptureSession;
class QVideoSink;

class LocalCamera : public QObject, public CameraFeed {
  Q_OBJECT
 public:
  explicit LocalCamera(std::shared_ptr<chapelcast::AudioRing> audio, QObject* parent = nullptr);
  ~LocalCamera() override;

  static QList<LocalDevice> cameras();
  static QList<LocalDevice> microphones();

  // Uses this camera from now on, whether or not it is plugged in right now.
  void start(const LocalDevice& camera);
  void stop();  // camera and sound
  bool running() const { return running_; }
  QString cameraName() const { return wanted_.name; }

  // An empty device means no sound.
  void setMicrophone(const LocalDevice& microphone);
  bool hearing() const;  // sound is arriving

  // Call about once a second.
  void poll();

  bool latestFrame(VideoFrame& out) const override;
  int64_t msSinceLastVideo() const override;

  // For tests: hand in a frame as if the camera had sent it.
  void onFrame(const QVideoFrame& frame);

 private:
  void openCamera();
  void closeCamera();
  void openMicrophone();
  void closeMicrophone();
  void readSound();
  void convertFrames();

  std::shared_ptr<chapelcast::AudioRing> audio_;
  bool running_ = false;
  LocalDevice wanted_;
  LocalDevice wantedMic_;

  QCameraDevice device_;  // last one opened; retried even when Qt's device list lags behind
  QCamera* camera_ = nullptr;
  QMediaCaptureSession* session_ = nullptr;
  QVideoSink* sink_ = nullptr;
  QElapsedTimer sinceOpen_;

  QAudioSource* source_ = nullptr;
  QIODevice* sound_ = nullptr;  // owned by source_
  QAudioFormat soundFormat_;
  std::vector<float> converted_;
  QByteArray leftover_;
  QElapsedTimer sinceMicOpen_;
  std::atomic<int64_t> lastSoundNs_{0};

  // Frames are converted on their own thread: many USB cameras send 1080p as JPEG, and decoding that
  // would make the buttons sluggish. Only the newest frame waits; older ones are dropped.
  std::thread converter_;
  std::mutex mailMutex_;
  std::condition_variable mailReady_;
  QVideoFrame mail_;
  bool quit_ = false;
  uint64_t generation_ = 0;  // frames from before a start/stop are ignored

  mutable std::mutex frameMutex_;
  VideoFrame frame_;
  std::atomic<int64_t> lastVideoNs_{0};
};
