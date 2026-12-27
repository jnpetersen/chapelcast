#pragma once
// What the output engine needs from a camera, whichever way it is connected (NDI or USB).

#include <chrono>
#include <cstdint>
#include <vector>

struct VideoFrame {
  int width = 0;
  int height = 0;
  int stride = 0;
  std::vector<uint8_t> data;  // BGRX/BGRA, top-down
  uint64_t seq = 0;           // increases with every new frame
};

class CameraFeed {
 public:
  virtual ~CameraFeed() = default;
  // Copies the newest frame into `out` if it is not the one `out` already holds. Any thread.
  virtual bool latestFrame(VideoFrame& out) const = 0;
  // Milliseconds since the last video frame arrived (large if never). Any thread.
  virtual int64_t msSinceLastVideo() const = 0;
};

inline int64_t steadyNowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
