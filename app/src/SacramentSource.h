#pragma once
// What the sacrament screen shows, as chosen by the operator:
//   * one video, looped, with its own sound (or silence); or
//   * one or more pictures, silent, crossfading in order. Pictures without their own words can get
//     a band with "Sacrament in Progress".
// If the video is missing, or nothing usable is chosen, a plain "Sacrament in Progress" screen is
// shown. The camera is never used as a fallback.
//
// apply()/start()/stop() are called on the UI thread; render() on the output thread.

#include "Config.h"
#include "MediaSource.h"

#include <QHash>
#include <QObject>
#include <QString>

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

class SacramentSource : public QObject {
  Q_OBJECT
 public:
  SacramentSource(std::shared_ptr<chapelcast::AudioRing> audio, QObject* parent = nullptr);

  // Rebuilds the slides / picks the video from the settings. Cheap to call again.
  void apply(const AppConfig& config);

  // Called when the sacrament screen goes on air / comes off air.
  void start();
  void stop();

  // Output thread: fills `out` (1920x1080 BGR24) for `elapsedMs` since the screen went on air.
  void render(int64_t elapsedMs, std::vector<uint8_t>& out);

  bool usingVideo() const { return usingVideo_; }
  QString summary() const { return summary_; }  // e.g. "3 pictures" or "Video: sacrament.mp4"
  QString warning() const { return warning_; }  // empty when all is well

  // Renders one 1920x1080 slide (image fitted on black, optional lower-third text) as BGR24.
  static std::vector<uint8_t> renderSlide(const QImage& image, const QString& lowerThird);

 signals:
  void changed();

 private:
  using Frame = std::shared_ptr<const std::vector<uint8_t>>;
  struct Slides {
    std::vector<Frame> frames;
    int holdMs = 20000;
    int fadeMs = 2000;
  };

  MediaSource* media_;
  bool onAir_ = false;             // UI thread
  QHash<QString, Frame> rendered_;  // UI thread: finished pictures, so small changes are instant
  std::mutex mutex_;
  std::shared_ptr<const Slides> slides_;  // guarded by mutex_
  std::vector<uint8_t> plain_;            // guarded by mutex_
  std::atomic<bool> usingVideo_{false};
  std::atomic<bool> videoChanged_{false};
  QString summary_;
  QString warning_;

  // Output-thread state.
  VideoFrame videoFrame_;
  std::vector<uint8_t> videoBgr_;
  bool haveVideoFrame_ = false;
};
