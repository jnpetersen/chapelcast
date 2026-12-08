#pragma once
// Receives one NDI source (video + audio) on a background thread.
//
// Video: the newest frame is kept (32-bit BGRX/BGRA) for the output engine to pick up.
// Audio: converted to 48 kHz stereo float and pushed into an AudioRing for the sound device.
// PTZ: preset recall goes over the same NDI connection.

#include <chapelcast/Audio.h>

#include <QString>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

struct VideoFrame {
  int width = 0;
  int height = 0;
  int stride = 0;
  std::vector<uint8_t> data;  // BGRX/BGRA, top-down
  uint64_t seq = 0;           // increases with every new frame
};

class NdiReceiver {
 public:
  explicit NdiReceiver(std::shared_ptr<chapelcast::AudioRing> audio);
  ~NdiReceiver();

  // Connects to `sourceName` (replacing any current connection). Returns false if NDI is missing.
  bool start(const QString& sourceName);
  void stop();

  QString sourceName() const;

  // Copies the newest frame into `out` if it is newer than `out.seq`. Returns true if copied.
  bool latestFrame(VideoFrame& out) const;
  // Milliseconds since the last video frame arrived (large if never).
  int64_t msSinceLastVideo() const;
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
