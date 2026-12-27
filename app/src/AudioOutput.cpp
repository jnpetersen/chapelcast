#include "AudioOutput.h"

#include "AudioDevices.h"

#include <QAudioSink>
#include <QLoggingCategory>

#include <algorithm>
#include <cstring>

Q_LOGGING_CATEGORY(lcAudio, "chapelcast.audio")

namespace {
QAudioDevice findVbCable() {
  for (const QAudioDevice& dev : currentAudioOutputs()) {
    if (isVbCable(dev)) return dev;
  }
  return {};
}
}  // namespace

bool isVbCable(const QAudioDevice& dev) {
  return dev.description().contains(QStringLiteral("CABLE Input"), Qt::CaseInsensitive);
}

QAudioFormat programFormat(const QAudioDevice& dev) {
  QAudioFormat format;
  format.setSampleRate(chapelcast::kSampleRate);
  format.setChannelCount(chapelcast::kChannels);
  format.setSampleFormat(QAudioFormat::Float);
  if (!dev.isFormatSupported(format)) format.setSampleFormat(QAudioFormat::Int16);
  return dev.isFormatSupported(format) ? format : QAudioFormat();
}

ProgramAudioDevice::ProgramAudioDevice(Render render, QAudioFormat::SampleFormat format)
    : render_(std::move(render)), format_(format) {}

qint64 ProgramAudioDevice::readData(char* data, qint64 maxlen) {
  const int bytesPerSample = format_ == QAudioFormat::Float ? 4 : 2;
  const size_t frames = static_cast<size_t>(maxlen) / (bytesPerSample * chapelcast::kChannels);
  if (frames == 0) return 0;

  if (format_ == QAudioFormat::Float) {
    render_(reinterpret_cast<float*>(data), frames);
  } else {
    scratch_.resize(frames * chapelcast::kChannels);
    render_(scratch_.data(), frames);
    auto* out = reinterpret_cast<int16_t*>(data);
    for (size_t i = 0; i < scratch_.size(); ++i)
      out[i] = static_cast<int16_t>(std::clamp(scratch_[i], -1.0f, 1.0f) * 32767.0f);
  }
  return static_cast<qint64>(frames) * bytesPerSample * chapelcast::kChannels;
}

AudioOutput::AudioOutput(std::shared_ptr<chapelcast::ProgramMixer> mixer, QObject* parent)
    : QObject(parent), mixer_(std::move(mixer)) {}

AudioOutput::~AudioOutput() { stop(); }

bool AudioOutput::vbCableInstalled() { return !findVbCable().isNull(); }
bool AudioOutput::vbCableIsDefaultSpeaker() {
  const QAudioDevice dev = findVbCable();
  return !dev.isNull() && dev.isDefault();
}

void AudioOutput::start() {
  stop();
  QAudioDevice dev = findVbCable();
  usingVbCable_ = !dev.isNull();
  if (dev.isNull()) {
    // Never fall back to the speakers: chapel sound from a laptop in the chapel would echo.
    status_ = QStringLiteral("VB-CABLE is not installed, so Zoom can\u2019t hear ChapelCast");
    qCWarning(lcAudio) << status_;
    return;
  }

  const QAudioFormat format = programFormat(dev);
  if (!format.isValid()) {
    const QAudioFormat pref = dev.preferredFormat();
    status_ = QStringLiteral("%1 does not accept 48 kHz stereo (it prefers %2 Hz). Set it to 48000 Hz in Windows Sound settings.")
                  .arg(dev.description())
                  .arg(pref.sampleRate());
    qCWarning(lcAudio) << status_;
    return;
  }

  device_ = std::make_unique<ProgramAudioDevice>([mixer = mixer_](float* out, size_t frames) { mixer->render(out, frames); },
                                                 format.sampleFormat());
  device_->open(QIODevice::ReadOnly);

  sink_ = new QAudioSink(dev, format, this);
  const int bytesPerFrame = format.bytesPerFrame();
  sink_->setBufferSize(bytesPerFrame * chapelcast::kSampleRate / 20);  // ~50 ms device buffer
  sink_->start(device_.get());

  status_ = QStringLiteral("Sending to VB-CABLE (choose \"CABLE Output\" as the Zoom microphone)");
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

