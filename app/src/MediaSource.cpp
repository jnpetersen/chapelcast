#include "MediaSource.h"

#include <chapelcast/Mixer.h>

#include <QAudioBuffer>
#include <QFileInfo>
#include <QImage>
#include <QLoggingCategory>
#include <QMediaPlayer>
#include <QVideoFrame>
#include <QVideoSink>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAudioBufferOutput>
#define CHAPELCAST_HAS_AUDIO_BUFFER_OUTPUT 1
#endif

#include <cstring>

Q_LOGGING_CATEGORY(lcMedia, "chapelcast.media")

MediaSource::MediaSource(std::shared_ptr<chapelcast::AudioRing> audio, QObject* parent)
    : QObject(parent), audio_(std::move(audio)) {
  player_ = new QMediaPlayer(this);
  sink_ = new QVideoSink(this);
  player_->setVideoSink(sink_);
  player_->setLoops(QMediaPlayer::Infinite);
  connect(sink_, &QVideoSink::videoFrameChanged, this, &MediaSource::onVideoFrame);

#ifdef CHAPELCAST_HAS_AUDIO_BUFFER_OUTPUT
  QAudioFormat fmt;
  fmt.setSampleRate(chapelcast::kSampleRate);
  fmt.setChannelCount(chapelcast::kChannels);
  fmt.setSampleFormat(QAudioFormat::Float);
  auto* bufferOut = new QAudioBufferOutput(fmt, this);
  player_->setAudioBufferOutput(bufferOut);
  connect(bufferOut, &QAudioBufferOutput::audioBufferReceived, this, &MediaSource::onAudioBuffer);
#else
  qCWarning(lcMedia) << "Qt" << QT_VERSION_STR << "has no QAudioBufferOutput: media audio is disabled in this build";
#endif

  connect(player_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& msg) {
    setStatus(QStringLiteral("Can't play %1: %2").arg(QFileInfo(path_).fileName(), msg));
  });
  connect(player_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
    if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia)
      setStatus(QStringLiteral("Ready: %1").arg(QFileInfo(path_).fileName()));
    else if (st == QMediaPlayer::InvalidMedia)
      setStatus(QStringLiteral("Not a playable video: %1").arg(QFileInfo(path_).fileName()));
  });
}

MediaSource::~MediaSource() { player_->stop(); }

void MediaSource::setStatus(const QString& s) {
  if (s == status_) return;
  status_ = s;
  qCInfo(lcMedia) << s;
  emit statusChanged();
}

bool MediaSource::fileExists() const { return !path_.isEmpty() && QFileInfo::exists(path_); }

void MediaSource::setFile(const QString& path) {
  path_ = path;
  hasVideo_ = false;
  {
    std::lock_guard<std::mutex> lock(frameMutex_);
    frame_.data.clear();  // keep seq increasing so consumers never mistake a new frame for an old one
  }
  player_->stop();
  if (path.isEmpty()) {
    player_->setSource(QUrl());
    setStatus(QString());
    return;
  }
  if (!fileExists()) {
    player_->setSource(QUrl());
    setStatus(QStringLiteral("File not found: %1").arg(path));
    return;
  }
  player_->setSource(QUrl::fromLocalFile(path));
  setStatus(QStringLiteral("Loading %1").arg(QFileInfo(path).fileName()));
}

void MediaSource::play() {
  if (!fileExists()) return;
  if (audio_) audio_->clear();
  player_->play();
}

void MediaSource::restart() {
  if (!fileExists()) return;
  if (audio_) audio_->clear();
  player_->setPosition(0);
  player_->play();
}

void MediaSource::pause() {
  if (fileExists()) player_->pause();
}

void MediaSource::rewind() {
  if (!fileExists()) return;
  player_->pause();
  player_->setPosition(0);
}

void MediaSource::onVideoFrame(const QVideoFrame& frame) {
  if (!frame.isValid()) return;
  // RGB32 in memory is B,G,R,0xFF on little-endian Windows/x86, i.e. exactly BGRX.
  QImage img = frame.toImage().convertToFormat(QImage::Format_RGB32);
  if (img.isNull()) return;
  std::lock_guard<std::mutex> lock(frameMutex_);
  frame_.width = img.width();
  frame_.height = img.height();
  frame_.stride = static_cast<int>(img.bytesPerLine());
  const size_t bytes = static_cast<size_t>(img.bytesPerLine()) * img.height();
  frame_.data.resize(bytes);
  std::memcpy(frame_.data.data(), img.constBits(), bytes);
  ++frame_.seq;
  hasVideo_ = true;
}

void MediaSource::onAudioBuffer(const QAudioBuffer& buffer) {
  if (!audio_ || !buffer.isValid()) return;
  const QAudioFormat fmt = buffer.format();
  const int channels = fmt.channelCount();
  const int frames = static_cast<int>(buffer.frameCount());
  if (channels <= 0 || frames <= 0) return;

  const float* samples = nullptr;
  if (fmt.sampleFormat() == QAudioFormat::Float) {
    samples = buffer.constData<float>();
  } else {
    // Defensive: convert other sample formats to float.
    floatScratch_.resize(static_cast<size_t>(frames) * channels);
    for (int i = 0; i < frames * channels; ++i)
      floatScratch_[i] = fmt.normalizedSampleValue(buffer.constData<char>() + i * fmt.bytesPerSample());
    samples = floatScratch_.data();
  }
  converted_.clear();
  chapelcast::interleavedToStereo48k(samples, channels, frames, fmt.sampleRate(), converted_);
  audio_->write(converted_.data(), converted_.size() / chapelcast::kChannels);
}

bool MediaSource::latestFrame(VideoFrame& out) const {
  std::lock_guard<std::mutex> lock(frameMutex_);
  if (frame_.seq == out.seq || frame_.data.empty()) return false;
  out.width = frame_.width;
  out.height = frame_.height;
  out.stride = frame_.stride;
  out.data = frame_.data;
  out.seq = frame_.seq;
  return true;
}
