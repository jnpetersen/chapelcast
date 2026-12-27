#include "chapelcast/Mixer.h"

#include <algorithm>
#include <cmath>

namespace chapelcast {

namespace {
constexpr size_t kMaxLatencyFrames = kSampleRate / 4;     // trim above 250 ms...
constexpr size_t kTargetLatencyFrames = kSampleRate / 10;  // ...back down to 100 ms
int msToFrames(int ms) { return ms * kSampleRate / 1000; }
}  // namespace

MonitorFeed::MonitorFeed() : ring_(kSampleRate) {}

void MonitorFeed::render(float* out, size_t frames) {
  std::fill(out, out + frames * kChannels, 0.0f);
  if (!on_) {
    reset();
    return;
  }
  ring_.trimTo(kMaxLatencyFrames, kTargetLatencyFrames);
  if (!primed_ && ring_.available() < std::max(kTargetLatencyFrames, frames)) return;
  primed_ = ring_.read(out, frames) == frames;
}

ProgramMixer::ProgramMixer(std::shared_ptr<AudioRing> camera, std::shared_ptr<AudioRing> media, FadeTimes times)
    : cameraRing_(std::move(camera)), mediaRing_(std::move(media)), times_(times) {}

void ProgramMixer::render(float* out, size_t frames) {
  const size_t samples = frames * kChannels;
  cameraBuf_.assign(samples, 0.0f);
  mediaBuf_.assign(samples, 0.0f);

  // Always drain both rings, live or not, so a source never "bursts" stale audio when it fades in.
  if (cameraRing_) {
    cameraRing_->trimTo(kMaxLatencyFrames, kTargetLatencyFrames);
    cameraRing_->read(cameraBuf_.data(), frames);
  }
  if (monitor_) monitor_->write(cameraBuf_.data(), frames);
  if (mediaRing_) {
    mediaRing_->trimTo(kMaxLatencyFrames, kTargetLatencyFrames);
    mediaRing_->read(mediaBuf_.data(), frames);
  }

  const auto live = static_cast<LiveSource>(live_.load());
  const float cameraTarget = cameraAudioAllowed(live) ? 1.0f : 0.0f;
  if (camera_.target() != cameraTarget) camera_.setTarget(cameraTarget, msToFrames(times_.cameraMs));
  const float mediaTarget = live == LiveSource::Sacrament ? 1.0f : 0.0f;
  if (media_.target() != mediaTarget)
    media_.setTarget(mediaTarget, msToFrames(mediaTarget > 0 ? times_.mediaInMs : times_.mediaOutMs));
  const float muteTarget = muted_ ? 0.0f : 1.0f;
  if (mute_.target() != muteTarget) mute_.setTarget(muteTarget, msToFrames(times_.muteMs));

  camera_.apply(cameraBuf_.data(), frames);
  media_.apply(mediaBuf_.data(), frames);
  for (size_t i = 0; i < samples; ++i) out[i] = cameraBuf_[i] + mediaBuf_[i];
  mute_.apply(out, frames);

  const float peak = peakLevel(out, frames);
  float prev = peak_.load();
  while (peak > prev && !peak_.compare_exchange_weak(prev, peak)) {
  }
}

void interleavedToStereo48k(const float* in, int channels, int frames, int sampleRate, std::vector<float>& out) {
  if (!in || channels <= 0 || frames <= 0 || sampleRate <= 0) return;
  auto sampleAt = [&](int frame, int ch) { return in[static_cast<size_t>(frame) * channels + std::min(ch, channels - 1)]; };

  if (sampleRate == kSampleRate) {
    const size_t start = out.size();
    out.resize(start + static_cast<size_t>(frames) * 2);
    for (int i = 0; i < frames; ++i) {
      out[start + i * 2] = sampleAt(i, 0);
      out[start + i * 2 + 1] = sampleAt(i, 1);
    }
    return;
  }
  const double ratio = static_cast<double>(sampleRate) / kSampleRate;
  const int outFrames = static_cast<int>(std::floor(frames / ratio));
  const size_t start = out.size();
  out.resize(start + static_cast<size_t>(outFrames) * 2);
  for (int i = 0; i < outFrames; ++i) {
    const double pos = i * ratio;
    const int i0 = static_cast<int>(pos);
    const int i1 = std::min(i0 + 1, frames - 1);
    const float f = static_cast<float>(pos - i0);
    for (int ch = 0; ch < 2; ++ch)
      out[start + i * 2 + ch] = sampleAt(i0, ch) + (sampleAt(i1, ch) - sampleAt(i0, ch)) * f;
  }
}

}  // namespace chapelcast
