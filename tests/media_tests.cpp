// Plays a small video through MediaSource and checks that pictures and sound both arrive, that it
// loops, and that pausing stops the sound. This is the sacrament video's path to Zoom.
#include "MediaSource.h"

#include <chapelcast/Audio.h>

#include <QElapsedTimer>
#include <QGuiApplication>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  auto ring = std::make_shared<chapelcast::AudioRing>(chapelcast::kSampleRate);
  MediaSource media(ring);
  VideoFrame frame;
  std::vector<float> buf(4800 * chapelcast::kChannels);
  const auto run = [&](int ms, int& frames, float& peak) {
    frames = 0;
    peak = 0;
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      if (media.latestFrame(frame)) ++frames;
      std::fill(buf.begin(), buf.end(), 0.f);
      ring->read(buf.data(), 480);
      for (float v : buf) peak = std::max(peak, std::fabs(v));
    }
  };
  int frames = 0;
  float peak = 0;
  media.setFile(QString::fromLocal8Bit(argv[1]));
  media.pause();  // preload, as the app does off air
  run(1500, frames, peak);
  std::printf("preload: %d frame(s), peak %.3f, %s\n", frames, peak, qPrintable(media.status()));
  const bool preloaded = frames >= 1 && peak == 0.f;
  media.restart();
  run(5000, frames, peak);  // longer than the 2 s file: must loop
  std::printf("playing: %d frames, peak %.3f, size %dx%d\n", frames, peak, frame.width, frame.height);
  const bool played = frames > 90 && peak > 0.02f && frame.width == 320;
  media.rewind();
  run(500, frames, peak);
  run(500, frames, peak);
  std::printf("paused: %d frames, peak %.3f\n", frames, peak);
  const bool quiet = peak == 0.f;
  std::printf("%s\n", preloaded && played && quiet ? "media tests passed" : "MEDIA TESTS FAILED");
  std::fflush(stdout);
  return preloaded && played && quiet ? 0 : 1;
}
