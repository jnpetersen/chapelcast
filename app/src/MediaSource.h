#pragma once
// Plays a media file (milestone-1 test: the sacrament video) and exposes its frames and audio the
// same way NdiReceiver does, so the output engine and mixer can crossfade between them.
//
// Video frames arrive through a QVideoSink; audio through QAudioBufferOutput (Qt 6.8+), converted to
// 48 kHz stereo float into an AudioRing. Nothing is played on the computer's speakers.

#include "NdiReceiver.h"  // VideoFrame

#include <chapelcast/Audio.h>

#include <QObject>
#include <QString>
#include <QUrl>

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

class QMediaPlayer;
class QVideoSink;
class QVideoFrame;
class QAudioBuffer;

class MediaSource : public QObject {
  Q_OBJECT
 public:
  explicit MediaSource(std::shared_ptr<chapelcast::AudioRing> audio, QObject* parent = nullptr);
  ~MediaSource() override;

  // Loads a file (does not start playing). Loops forever once played. Empty path unloads.
  void setFile(const QString& path);
  QString file() const { return path_; }
  bool fileExists() const;

  void play();
  void restart();  // from the beginning
  void pause();
  void rewind();  // pause on the first picture, ready for the next time

  // Same contract as NdiReceiver::latestFrame.
  bool latestFrame(VideoFrame& out) const;
  bool hasVideo() const { return hasVideo_; }
  QString status() const { return status_; }

 signals:
  void statusChanged();

 private:
  void onVideoFrame(const QVideoFrame& frame);
  void onAudioBuffer(const QAudioBuffer& buffer);
  void setStatus(const QString& s);

  std::shared_ptr<chapelcast::AudioRing> audio_;
  QMediaPlayer* player_ = nullptr;
  QVideoSink* sink_ = nullptr;
  QString path_;
  QString status_;
  mutable std::mutex frameMutex_;
  VideoFrame frame_;
  std::atomic<bool> hasVideo_{false};
  std::vector<float> converted_;
  std::vector<float> floatScratch_;
};
