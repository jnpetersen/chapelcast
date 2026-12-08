#pragma once
// The program audio mixer: camera audio and media (sacrament) audio, each with its own fade,
// then the operator's mute. Enforces the plan's rule that camera audio is heard only while the
// camera is live, and is never used as a fallback.

#include "chapelcast/Audio.h"

#include <atomic>
#include <memory>
#include <vector>

namespace chapelcast {

struct FadeTimes {
  int cameraMs = 750;     // camera audio in/out, matches the video crossfade
  int mediaInMs = 750;    // sacrament audio fade-in
  int mediaOutMs = 2000;  // sacrament audio fade-out when returning to the camera
  int muteMs = 50;        // operator mute: fast but click-free
};

class ProgramMixer {
 public:
  ProgramMixer(std::shared_ptr<AudioRing> camera, std::shared_ptr<AudioRing> media, FadeTimes times = {});

  // Any thread.
  void setLive(LiveSource live) { live_ = static_cast<int>(live); }
  void setMuted(bool muted) { muted_ = muted; }
  float takePeak() { return peak_.exchange(0.0f); }

  // Audio thread: fills `out` with `frames` interleaved stereo frames.
  void render(float* out, size_t frames);

  // For tests and status: current gains.
  float cameraGain() const { return camera_.current(); }
  float mediaGain() const { return media_.current(); }

 private:
  std::shared_ptr<AudioRing> cameraRing_;
  std::shared_ptr<AudioRing> mediaRing_;
  FadeTimes times_;
  std::atomic<int> live_{static_cast<int>(LiveSource::StandBy)};
  std::atomic<bool> muted_{false};
  std::atomic<float> peak_{0.0f};
  GainRamp camera_{0.0f};
  GainRamp media_{0.0f};
  GainRamp mute_{1.0f};
  std::vector<float> cameraBuf_;
  std::vector<float> mediaBuf_;
};

// Converts interleaved float audio (any channel count, any rate) into 48 kHz stereo, appended to
// `out`. Mono is copied to both sides; channels beyond two are ignored.
void interleavedToStereo48k(const float* in, int channels, int frames, int sampleRate, std::vector<float>& out);

}  // namespace chapelcast
