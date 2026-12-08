#include "chapelcast/Audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace chapelcast {

void planarToStereo48k(const float* planar, int channels, int samples, int channelStrideBytes,
                       int sampleRate, std::vector<float>& out) {
  if (!planar || channels <= 0 || samples <= 0 || sampleRate <= 0) return;
  const auto* base = reinterpret_cast<const uint8_t*>(planar);
  const float* left = reinterpret_cast<const float*>(base);
  const float* right = channels > 1 ? reinterpret_cast<const float*>(base + channelStrideBytes) : left;

  if (sampleRate == kSampleRate) {
    const size_t start = out.size();
    out.resize(start + static_cast<size_t>(samples) * 2);
    float* d = out.data() + start;
    for (int i = 0; i < samples; ++i) {
      d[i * 2] = left[i];
      d[i * 2 + 1] = right[i];
    }
    return;
  }

  const double ratio = static_cast<double>(sampleRate) / kSampleRate;  // source samples per output sample
  const int outSamples = static_cast<int>(std::floor(samples / ratio));
  const size_t start = out.size();
  out.resize(start + static_cast<size_t>(outSamples) * 2);
  float* d = out.data() + start;
  for (int i = 0; i < outSamples; ++i) {
    const double pos = i * ratio;
    const int i0 = static_cast<int>(pos);
    const int i1 = std::min(i0 + 1, samples - 1);
    const float f = static_cast<float>(pos - i0);
    d[i * 2] = left[i0] + (left[i1] - left[i0]) * f;
    d[i * 2 + 1] = right[i0] + (right[i1] - right[i0]) * f;
  }
}

AudioRing::AudioRing(size_t capacityFrames)
    : buf_((capacityFrames + 1) * kChannels, 0.0f), cap_(capacityFrames + 1) {}

size_t AudioRing::available() const {
  const size_t h = head_.load(std::memory_order_acquire);
  const size_t t = tail_.load(std::memory_order_acquire);
  return (h + cap_ - t) % cap_;
}

size_t AudioRing::write(const float* in, size_t frames) {
  const size_t h = head_.load(std::memory_order_relaxed);
  const size_t t = tail_.load(std::memory_order_acquire);
  const size_t freeFrames = cap_ - 1 - (h + cap_ - t) % cap_;
  const size_t n = std::min(frames, freeFrames);
  const size_t first = std::min(n, cap_ - h);
  std::memcpy(&buf_[h * kChannels], in, first * kChannels * sizeof(float));
  if (n > first) std::memcpy(&buf_[0], in + first * kChannels, (n - first) * kChannels * sizeof(float));
  head_.store((h + n) % cap_, std::memory_order_release);
  return n;
}

size_t AudioRing::read(float* out, size_t frames) {
  const size_t t = tail_.load(std::memory_order_relaxed);
  const size_t h = head_.load(std::memory_order_acquire);
  const size_t avail = (h + cap_ - t) % cap_;
  const size_t n = std::min(frames, avail);
  const size_t first = std::min(n, cap_ - t);
  std::memcpy(out, &buf_[t * kChannels], first * kChannels * sizeof(float));
  if (n > first) std::memcpy(out + first * kChannels, &buf_[0], (n - first) * kChannels * sizeof(float));
  tail_.store((t + n) % cap_, std::memory_order_release);
  return n;
}

size_t AudioRing::trimTo(size_t maxFrames, size_t targetFrames) {
  const size_t avail = available();
  if (avail <= maxFrames || targetFrames >= avail) return 0;
  const size_t skip = avail - targetFrames;
  const size_t t = tail_.load(std::memory_order_relaxed);
  tail_.store((t + skip) % cap_, std::memory_order_release);
  return skip;
}

void AudioRing::clear() {
  tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release);
}

void GainRamp::setTarget(float target, int frames) {
  target_ = target;
  if (frames <= 0) {
    current_ = target;
    remaining_ = 0;
    step_ = 0.0f;
    return;
  }
  remaining_ = frames;
  step_ = (target_ - current_) / static_cast<float>(frames);
}

void GainRamp::apply(float* s, size_t frames) {
  for (size_t i = 0; i < frames; ++i) {
    if (remaining_ > 0) {
      current_ += step_;
      if (--remaining_ == 0) current_ = target_;
    }
    s[i * 2] *= current_;
    s[i * 2 + 1] *= current_;
  }
}

float peakLevel(const float* s, size_t frames) {
  float peak = 0.0f;
  for (size_t i = 0; i < frames * kChannels; ++i) peak = std::max(peak, std::fabs(s[i]));
  return std::min(peak, 1.0f);
}

}  // namespace chapelcast
