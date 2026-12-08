#include "AudioOutput.h"

#include <QAudioSink>
#include <QLoggingCategory>
#include <QMediaDevices>

#include <algorithm>
#include <cstring>

Q_LOGGING_CATEGORY(lcAudio, "chapelcast.audio")

namespace {
constexpr int kRampFrames = chapelcast::kSampleRate / 20;  // 50 ms: fast but click-free
constexpr size_t kMaxLatencyFrames = chapelcast::kSampleRate / 4;   // trim above 250 ms...
constexpr size_t kTargetLatencyFrames = chapelcast::kSampleRate / 10;  // ...back down to 100 ms

QAudioDevice findVbCable() {
  for (const QAudioDevice& dev : QMediaDevices::audioOutputs()) {
    if (dev.description().contains(QStringLiteral("CABLE Input"), Qt::CaseInsensitive)) return dev;
  }
  return {};
}
}  // namespace

ProgramAudioDevice::ProgramAudioDevice(std::shared_ptr<chapelcast::AudioRing> ring,
                                       QAudioFormat::SampleFormat format)
    : ring_(std::move(ring)), format_(format) {}

qint64 ProgramAudioDevice::readData(char* data, qint64 maxlen) {
  const int bytesPerSample = format_ == QAudioFormat::Float ? 4 : 2;
  const size_t frames = static_cast<size_t>(maxlen) / (bytesPerSample * chapelcast::kChannels);
  if (frames == 0) return 0;

  ring_->trimTo(kMaxLatencyFrames, kTargetLatencyFrames);
  scratch_.assign(frames * chapelcast::kChannels, 0.0f);
  ring_->read(scratch_.data(), frames);  // shortfall stays silent

  const float muteTarget = mutedTarget_ ? 0.0f : 1.0f;
  if (mute_.target() != muteTarget) mute_.setTarget(muteTarget, kRampFrames);
  const float cameraTarget = cameraTarget_ ? 1.0f : 0.0f;
  if (camera_.target() != cameraTarget) camera_.setTarget(cameraTarget, kRampFrames);
  camera_.apply(scratch_.data(), frames);
  mute_.apply(scratch_.data(), frames);

  const float peak = chapelcast::peakLevel(scratch_.data(), frames);
  float prev = peak_.load();
  while (peak > prev && !peak_.compare_exchange_weak(prev, peak)) {
  }

  if (format_ == QAudioFormat::Float) {
    std::memcpy(data, scratch_.data(), frames * chapelcast::kChannels * sizeof(float));
  } else {
    auto* out = reinterpret_cast<int16_t*>(data);
    for (size_t i = 0; i < frames * chapelcast::kChannels; ++i)
      out[i] = static_cast<int16_t>(std::clamp(scratch_[i], -1.0f, 1.0f) * 32767.0f);
  }
  return static_cast<qint64>(frames) * bytesPerSample * chapelcast::kChannels;
}

AudioOutput::AudioOutput(std::shared_ptr<chapelcast::AudioRing> ring, QObject* parent)
    : QObject(parent), ring_(std::move(ring)) {}

AudioOutput::~AudioOutput() { stop(); }

bool AudioOutput::vbCableInstalled() { return !findVbCable().isNull(); }

void AudioOutput::start() {
  stop();
  QAudioDevice dev = findVbCable();
  usingVbCable_ = !dev.isNull();
  if (!usingVbCable_) dev = QMediaDevices::defaultAudioOutput();
  if (dev.isNull()) {
    status_ = QStringLiteral("No audio output device found");
    qCWarning(lcAudio) << status_;
    return;
  }

  QAudioFormat format;
  format.setSampleRate(chapelcast::kSampleRate);
  format.setChannelCount(chapelcast::kChannels);
  format.setSampleFormat(QAudioFormat::Float);
  if (!dev.isFormatSupported(format)) format.setSampleFormat(QAudioFormat::Int16);
  if (!dev.isFormatSupported(format)) {
    const QAudioFormat pref = dev.preferredFormat();
    status_ = QStringLiteral("%1 does not accept 48 kHz stereo (it prefers %2 Hz). Set it to 48000 Hz in Windows Sound settings.")
                  .arg(dev.description())
                  .arg(pref.sampleRate());
    qCWarning(lcAudio) << status_;
    return;
  }

  device_ = std::make_unique<ProgramAudioDevice>(ring_, format.sampleFormat());
  device_->setMuted(muted_);
  device_->setCameraAudioAllowed(cameraAllowed_);
  device_->open(QIODevice::ReadOnly);

  sink_ = new QAudioSink(dev, format, this);
  const int bytesPerFrame = format.bytesPerFrame();
  sink_->setBufferSize(bytesPerFrame * chapelcast::kSampleRate / 20);  // ~50 ms device buffer
  sink_->start(device_.get());

  status_ = usingVbCable_ ? QStringLiteral("Sending to VB-CABLE (choose \"CABLE Output\" as the Zoom microphone)")
                          : QStringLiteral("VB-CABLE not found: playing on %1 instead").arg(dev.description());
  qCInfo(lcAudio) << "audio output:" << dev.description() << format.sampleFormat() << "-" << status_;
}

void AudioOutput::stop() {
  if (sink_) {
    sink_->stop();
    delete sink_;
    sink_ = nullptr;
  }
  device_.reset();
}

void AudioOutput::setMuted(bool muted) {
  muted_ = muted;
  if (device_) device_->setMuted(muted);
}

void AudioOutput::setCameraAudioAllowed(bool allowed) {
  cameraAllowed_ = allowed;
  if (device_) device_->setCameraAudioAllowed(allowed);
}

float AudioOutput::takePeak() { return device_ ? device_->takePeak() : 0.0f; }
