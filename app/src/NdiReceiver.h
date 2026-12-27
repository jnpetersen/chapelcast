#pragma once
// Receives one NDI source (video + audio) on a background thread.
//
// Video: the newest frame is kept (32-bit BGRX/BGRA) for the output engine to pick up.
// Audio: converted to 48 kHz stereo float and pushed into an AudioRing for the sound device.
// PTZ: preset recall goes over the same NDI connection.

#include "CameraFeed.h"

#include <chapelcast/Audio.h>

#include <QString>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class NdiReceiver : public CameraFeed {
 public:
  explicit NdiReceiver(std::shared_ptr<chapelcast::AudioRing> audio);
  ~NdiReceiver() override;

  // Connects to `sourceName` (replacing any current connection). Returns false if NDI is missing.
  bool start(const QString& sourceName);
  void stop();

  QString sourceName() const;

  bool latestFrame(VideoFrame& out) const override;
  int64_t msSinceLastVideo() const override;
  // True once the camera reports that it can be steered.
  bool ptzSupported() const { return ptzSupported_; }
  // Recalls a PTZ preset (0..99). Returns false if not connected or unsupported.
  bool recallPreset(int preset, float speed = 1.0f);

 private:
  void run();

  std::shared_ptr<chapelcast::AudioRing> audio_;
  mutable std::mutex frameMutex_;
  VideoFrame frame_;
  std::atomic<int64_t> lastVideoNs_{0};

  mutable std::mutex recvMutex_;  // guards recv_ against PTZ calls during start/stop
  void* recv_ = nullptr;          // NDIlib_recv_instance_t
  QString sourceName_;

  std::thread thread_;
  std::atomic<bool> running_{false};
  std::atomic<bool> ptzSupported_{false};
};
