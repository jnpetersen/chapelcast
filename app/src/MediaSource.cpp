#include "MediaSource.h"

#include "QtMedia.h"

#include <QAudioBuffer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMediaPlayer>
#include <QVideoFrame>
#include <QVideoSink>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAudioBufferOutput>
#define CHAPELCAST_HAS_AUDIO_BUFFER_OUTPUT 1
#endif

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
  if (!toBgrx(frame, incoming_)) return;
  std::lock_guard<std::mutex> lock(frameMutex_);
  incoming_.seq = frame_.seq + 1;
  std::swap(frame_, incoming_);
  hasVideo_ = true;
}

void MediaSource::onAudioBuffer(const QAudioBuffer& buffer) {
  if (!audio_) return;
  converted_.clear();
  appendStereo48k(buffer, converted_);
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
