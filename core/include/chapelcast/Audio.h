#pragma once
// Audio building blocks: format conversion, a lock-free ring buffer, gain ramps, and the
// rule that decides which source is allowed to be heard. No platform or Qt dependencies.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace chapelcast {

// Everything inside ChapelCast is 48 kHz, stereo, 32-bit float, interleaved (L R L R ...).
constexpr int kSampleRate = 48000;
constexpr int kChannels = 2;

// Converts planar float audio (one block of `samples` floats per channel, `channelStrideBytes`
// apart) at `sampleRate` into interleaved stereo float at 48 kHz, appended to `out`.
// Mono is copied to both sides; channels beyond two are ignored.
// Resampling (only needed for non-48k sources) is linear and per block.
void planarToStereo48k(const float* planar, int channels, int samples, int channelStrideBytes,
                       int sampleRate, std::vector<float>& out);

// Single-producer / single-consumer ring of interleaved stereo float frames.
// The producer (network receive thread) calls write(); the consumer (audio device thread) calls
// read() and trimTo(). Neither blocks.
class AudioRing {
 public:
  explicit AudioRing(size_t capacityFrames);

  // Writes up to `frames` frames; returns how many fit. Excess is dropped (never blocks).
  size_t write(const float* interleaved, size_t frames);
  // Reads up to `frames` frames; returns how many were available.
  size_t read(float* interleaved, size_t frames);
  // Frames currently buffered.
  size_t available() const;
  // Consumer side: if more than `maxFrames` are buffered, skip the oldest so `targetFrames`
  // remain. Keeps latency bounded when the source clock runs faster than the sound card.
  // Returns frames skipped.
  size_t trimTo(size_t maxFrames, size_t targetFrames);
  // Consumer side: discard everything.
  void clear();

 private:
  std::vector<float> buf_;
  size_t cap_;  // in frames; one slot always left empty
  std::atomic<size_t> head_{0};  // next write position (frames)
  std::atomic<size_t> tail_{0};  // next read position (frames)
};

// Linear gain ramp applied per frame. Used for mute and for source fades so changes never click.
class GainRamp {
 public:
  explicit GainRamp(float initial = 1.0f) : current_(initial), target_(initial) {}
  // Moves to `target` over `frames` frames (0 = immediately).
  void setTarget(float target, int frames);
  float target() const { return target_; }
  float current() const { return current_; }
  bool settled() const { return remaining_ == 0; }
  // Multiplies interleaved stereo `frames` in place.
  void apply(float* interleaved, size_t frames);

 private:
  float current_;
  float target_;
  float step_ = 0.0f;
  int remaining_ = 0;
};

// Peak level (0..1) of interleaved samples.
float peakLevel(const float* interleaved, size_t frames);

// What is on the virtual camera right now.
enum class LiveSource { Camera, Sacrament, StandBy /* "We'll be right back" */ };

// The core safety rule from the plan: camera audio may only be heard while the camera is the
// live source. It is never a fallback for anything else.
constexpr bool cameraAudioAllowed(LiveSource live) { return live == LiveSource::Camera; }

}  // namespace chapelcast
