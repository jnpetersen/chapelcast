// LocalCamera without a real camera: frames are handed in the way a USB camera delivers them.
// With an argument, also the sound path: a tone is played into the output device whose name
// contains argv[1] and must arrive from the microphone whose name contains argv[2]
// (VB-CABLE's two ends on Windows).
#include "AudioDevices.h"
#include "LocalCamera.h"
#include "QtMedia.h"

#include <QAudioSink>
#include <QBuffer>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QVideoFrame>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static int g_failures = 0;
#define CHECK(c) \
  do { if (!(c)) { std::printf("FAILED line %d: %s\n", __LINE__, #c); ++g_failures; } } while (0)

static void spin(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
}

static QVideoFrame rgbFrame(int w, int h, QRgb color) {
  QVideoFrame f(QVideoFrameFormat(QSize(w, h), QVideoFrameFormat::Format_BGRX8888));
  f.map(QVideoFrame::WriteOnly);
  for (int y = 0; y < h; ++y) {
    auto* line = reinterpret_cast<QRgb*>(f.bits(0) + y * f.bytesPerLine(0));
    std::fill(line, line + w, color);
  }
  f.unmap();
  return f;
}

// YUY2, what most webcams send uncompressed.
static QVideoFrame yuyvFrame(int w, int h, uint8_t y, uint8_t u, uint8_t v) {
  QVideoFrame f(QVideoFrameFormat(QSize(w, h), QVideoFrameFormat::Format_YUYV));
  f.map(QVideoFrame::WriteOnly);
  for (int row = 0; row < h; ++row)
    for (int x = 0; x < w; x += 2) {
      uint8_t* p = f.bits(0) + row * f.bytesPerLine(0) + x * 2;
      p[0] = y; p[1] = u; p[2] = y; p[3] = v;
    }
  f.unmap();
  return f;
}

static void testPicture() {
  auto ring = std::make_shared<chapelcast::AudioRing>(chapelcast::kSampleRate);
  LocalCamera cam(ring);
  VideoFrame out;
  cam.start({"no-such-id", "Not plugged in"});
  CHECK(cam.running() && !cam.latestFrame(out) && cam.msSinceLastVideo() > 100000);
  cam.onFrame(rgbFrame(1280, 720, qRgb(200, 100, 50)));
  spin(200);
  CHECK(cam.latestFrame(out) && out.width == 1280 && out.height == 720 && cam.msSinceLastVideo() < 1000);
  CHECK(out.data.size() > 3 && out.data[0] == 50 && out.data[1] == 100 && out.data[2] == 200);
  CHECK(!cam.latestFrame(out));  // nothing newer
  cam.onFrame(yuyvFrame(640, 480, 235, 128, 128));  // white
  spin(200);
  CHECK(cam.latestFrame(out) && out.width == 640 && out.data[0] > 245 && out.data[1] > 245 && out.data[2] > 245);

  // Many frames at once: nothing piles up, the newest one wins.
  for (int i = 0; i < 40; ++i) cam.onFrame(rgbFrame(1920, 1080, qRgb(i, i, i)));
  spin(400);
  CHECK(cam.latestFrame(out) && out.width == 1920 && out.data[0] == 39);

  // Stopping forgets the picture's age, so the program goes to "We'll be right back".
  cam.stop();
  CHECK(!cam.running() && cam.msSinceLastVideo() > 100000);
}

static void testSound(const QString& speaker, const QString& microphone) {
  QAudioDevice outDev;
  for (const QAudioDevice& d : currentAudioOutputs())
    if (d.description().contains(speaker, Qt::CaseInsensitive)) outDev = d;
  LocalDevice mic;
  for (const QAudioDevice& d : currentAudioInputs()) {
    std::printf("input: %s\n", qPrintable(d.description()));
    if (d.description().contains(microphone, Qt::CaseInsensitive)) mic = {QString::fromUtf8(d.id()), d.description()};
  }
  CHECK(!outDev.isNull() && !mic.name.isEmpty());
  if (outDev.isNull() || mic.name.isEmpty()) return;

  auto ring = std::make_shared<chapelcast::AudioRing>(chapelcast::kSampleRate);
  LocalCamera cam(ring);
  cam.start({"", "Not plugged in"});
  cam.setMicrophone(mic);

  QAudioFormat fmt;
  fmt.setSampleRate(48000);
  fmt.setChannelCount(2);
  fmt.setSampleFormat(QAudioFormat::Int16);
  QByteArray pcm(48000 * 4 * 9, 0);
  auto* s = reinterpret_cast<int16_t*>(pcm.data());
  for (int i = 0; i < 48000 * 9; ++i) s[i * 2] = s[i * 2 + 1] = static_cast<int16_t>(12000 * std::sin(i * 2 * 3.14159265 * 1000 / 48000));
  QBuffer buffer(&pcm);
  buffer.open(QIODevice::ReadOnly);
  QAudioSink sink(outDev, fmt);
  sink.start(&buffer);

  std::vector<float> got, chunk(48000 * 2);
  qint64 longestGap = 0;
  const auto listen = [&](int ms) {
    got.clear();
    longestGap = 0;
    qint64 last = 0;
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
      spin(10);
      const size_t n = ring->read(chunk.data(), 48000);
      if (n > 0) {
        longestGap = std::max(longestGap, t.elapsed() - last);
        last = t.elapsed();
      }
      got.insert(got.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(n * 2));
    }
  };
  listen(4000);  // let everything settle
  std::printf("playing: state %d, error %d, %lld ms\n", int(sink.state()), int(sink.error()), static_cast<long long>(sink.processedUSecs() / 1000));
  CHECK(cam.hearing());
  listen(2000);
  float peak = 0;
  int crossings = 0;
  for (size_t i = 2; i < got.size(); i += 2) {
    peak = std::max(peak, std::fabs(got[i]));
    crossings += got[i] >= 0 && got[i - 2] < 0;
  }
  const double seconds = got.size() / 2 / 48000.0;
  std::printf("sound: %.2f s in 2 s, peak %.3f, %.0f Hz, longest wait %d ms\n", seconds, peak, seconds > 0 ? crossings / seconds : 0, int(longestGap));
  CHECK(seconds > 1.8 && seconds < 2.2);
  CHECK(longestGap < 100);  // the mixer keeps about 100 ms in hand
  CHECK(peak > 0.1f);
  CHECK(std::fabs(crossings / std::max(seconds, 0.1) - 1000) < 30);  // right pitch, no gaps
  cam.setMicrophone({});
  listen(500);
  CHECK(!cam.hearing() && got.empty());
}

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  std::printf("%d camera(s), %d microphone(s)\n", int(LocalCamera::cameras().size()), int(LocalCamera::microphones().size()));
  testPicture();
  if (argc > 2) testSound(QString::fromLocal8Bit(argv[1]), QString::fromLocal8Bit(argv[2]));
  std::printf(g_failures ? "%d check(s) failed\n" : "local camera tests passed\n", g_failures);
  std::fflush(stdout);
  return g_failures ? 1 : 0;
}
