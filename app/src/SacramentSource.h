#pragma once
// What the sacrament screen shows, per the ward's choice:
//   * Video  – the ward's local video (checked against the STS's recorded size), looped, with its
//              own audio (or silence). Falls back to Images if missing or not the assigned file.
//   * Images – the ward's ordered images as a silent slideshow with crossfades. Images without their
//              own text get the stake's lower-third band ("Sacrament in Progress").
// If nothing usable exists, a plain "Sacrament in Progress" screen is shown.
//
// apply()/start()/stop() are called on the UI thread; render() on the output thread.

#include "Config.h"
#include "MediaSource.h"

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
  QString summary() const { return summary_; }  // e.g. "3 images" or "Video: sacrament.mp4"
  QString warning() const { return warning_; }  // empty when all is well

  // Renders one 1920x1080 slide (image fitted on black, optional lower-third text) as BGR24.
  static std::vector<uint8_t> renderSlide(const QImage& image, const QString& lowerThird);

 signals:
  void changed();

 private:
  struct Slides {
    std::vector<std::vector<uint8_t>> frames;
    int holdMs = 20000;
    int fadeMs = 2000;
  };

  MediaSource* media_;
  std::mutex mutex_;
  std::shared_ptr<const Slides> slides_;  // guarded by mutex_
  std::vector<uint8_t> plain_;            // guarded by mutex_
  std::atomic<bool> usingVideo_{false};
  QString summary_;
  QString warning_;

  // Output-thread state.
  VideoFrame videoFrame_;
  std::vector<uint8_t> videoBgr_;
  bool haveVideoFrame_ = false;
};
