// Minimal self-contained tests for chapelcast_core (no test framework dependency).
#include <chapelcast/Audio.h>
#include <chapelcast/VideoConvert.h>

#include <cmath>
#include <cstdio>
#include <vector>

using namespace chapelcast;

static int g_failures = 0;
#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
      ++g_failures;                                                    \
    }                                                                  \
  } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

static void testFitRect() {
  FitRect r = fitRect(1920, 1080, 1920, 1080);
  CHECK(r.x == 0 && r.y == 0 && r.w == 1920 && r.h == 1080);
  r = fitRect(1280, 720, 1920, 1080);  // same aspect, upscaled
  CHECK(r.x == 0 && r.y == 0 && r.w == 1920 && r.h == 1080);
  r = fitRect(1440, 1080, 1920, 1080);  // 4:3 -> pillarbox
  CHECK(r.w == 1440 && r.h == 1080 && r.x == 240 && r.y == 0);
  r = fitRect(1920, 800, 1920, 1080);  // wide -> letterbox
  CHECK(r.w == 1920 && r.h == 800 && r.x == 0 && r.y == 140);
  r = fitRect(0, 10, 1920, 1080);
  CHECK(r.w == 0 && r.h == 0);
}

static void testBgraSameSize() {
  const int w = 4, h = 2, stride = w * 4 + 8;  // padded stride
  std::vector<uint8_t> src(static_cast<size_t>(stride) * h, 0xEE);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      uint8_t* p = &src[static_cast<size_t>(y) * stride + x * 4];
      p[0] = static_cast<uint8_t>(x);       // B
      p[1] = static_cast<uint8_t>(y);       // G
      p[2] = static_cast<uint8_t>(x + y);   // R
      p[3] = 255;
    }
  std::vector<uint8_t> dst(static_cast<size_t>(w) * h * 3, 0x11);
  bgraToBgr24Fit(src.data(), w, h, stride, dst.data(), w, h);
  bool ok = true;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const uint8_t* d = &dst[(static_cast<size_t>(y) * w + x) * 3];
      ok &= d[0] == x && d[1] == y && d[2] == x + y;
    }
  CHECK(ok);
}

static void testBgraPillarbox() {
  // 2x2 white source into 8x4 destination: centered 4x4 white, black bars on both sides.
  std::vector<uint8_t> src(2 * 2 * 4, 255);
  std::vector<uint8_t> dst(8 * 4 * 3, 0x55);
  bgraToBgr24Fit(src.data(), 2, 2, 8, dst.data(), 8, 4);
  auto px = [&](int x, int y) { return dst[(static_cast<size_t>(y) * 8 + x) * 3]; };
  CHECK(px(0, 0) == 0 && px(1, 3) == 0);    // left bar
  CHECK(px(6, 0) == 0 && px(7, 3) == 0);    // right bar
  CHECK(px(2, 0) == 255 && px(5, 3) == 255);  // image
}

static void testPlanarToStereo() {
  // Stereo 48k: interleave.
  std::vector<float> planar = {1, 2, 3, /*R*/ -1, -2, -3};
  std::vector<float> out;
  planarToStereo48k(planar.data(), 2, 3, 3 * sizeof(float), 48000, out);
  CHECK(out.size() == 6);
  CHECK(out[0] == 1 && out[1] == -1 && out[4] == 3 && out[5] == -3);

  // Mono: duplicated.
  out.clear();
  std::vector<float> mono = {0.5f, 0.25f};
  planarToStereo48k(mono.data(), 1, 2, 2 * sizeof(float), 48000, out);
  CHECK(out.size() == 4 && out[0] == 0.5f && out[1] == 0.5f && out[3] == 0.25f);

  // 24k -> 48k doubles the sample count (minus the tail), linear in between.
  out.clear();
  std::vector<float> slow = {0, 1, 2, 3, /*R*/ 0, 1, 2, 3};
  planarToStereo48k(slow.data(), 2, 4, 4 * sizeof(float), 24000, out);
  CHECK(out.size() == 16);
  CHECK_NEAR(out[2], 0.5f, 1e-6f);  // frame 1 left = halfway between 0 and 1

  // Bad input is ignored.
  out.clear();
  planarToStereo48k(nullptr, 2, 10, 40, 48000, out);
  CHECK(out.empty());
}

static void testAudioRing() {
  AudioRing ring(4);  // 4 frames
  float in[10] = {1, 1, 2, 2, 3, 3, 4, 4, 5, 5};
  CHECK(ring.write(in, 5) == 4);  // only 4 fit
  CHECK(ring.available() == 4);
  float out[10] = {};
  CHECK(ring.read(out, 2) == 2);
  CHECK(out[0] == 1 && out[3] == 2);
  CHECK(ring.write(in + 8, 1) == 1);  // wraps
  CHECK(ring.read(out, 10) == 3);
  CHECK(out[0] == 3 && out[2] == 4 && out[4] == 5);
  CHECK(ring.available() == 0);

  // trimTo keeps the newest frames.
  AudioRing big(100);
  std::vector<float> ramp(100 * 2);
  for (int i = 0; i < 100; ++i) ramp[i * 2] = ramp[i * 2 + 1] = static_cast<float>(i);
  big.write(ramp.data(), 100);
  CHECK(big.trimTo(50, 10) == 90);
  CHECK(big.available() == 10);
  big.read(out, 1);
  CHECK(out[0] == 90);
  CHECK(big.trimTo(50, 10) == 0);  // under the limit: untouched
  big.clear();
  CHECK(big.available() == 0);
}

static void testGainRamp() {
  GainRamp g(1.0f);
  std::vector<float> s(8, 1.0f);  // 4 frames
  g.setTarget(0.0f, 4);
  g.apply(s.data(), 4);
  CHECK_NEAR(s[0], 0.75f, 1e-6f);
  CHECK_NEAR(s[6], 0.0f, 1e-6f);
  CHECK(g.settled() && g.current() == 0.0f);
  std::vector<float> t(4, 1.0f);
  g.apply(t.data(), 2);
  CHECK(t[0] == 0.0f && t[3] == 0.0f);  // stays muted
  g.setTarget(1.0f, 0);
  CHECK(g.current() == 1.0f);
}

static void testPeakAndPolicy() {
  float s[4] = {0.1f, -0.8f, 0.3f, 2.0f};
  CHECK_NEAR(peakLevel(s, 1), 0.8f, 1e-6f);
  CHECK(peakLevel(s, 2) == 1.0f);  // clamped
  CHECK(cameraAudioAllowed(LiveSource::Camera));
  CHECK(!cameraAudioAllowed(LiveSource::Sacrament));
  CHECK(!cameraAudioAllowed(LiveSource::StandBy));
}

int main() {
  testFitRect();
  testBgraSameSize();
  testBgraPillarbox();
  testPlanarToStereo();
  testAudioRing();
  testGainRamp();
  testPeakAndPolicy();
  if (g_failures) {
    std::printf("%d check(s) failed\n", g_failures);
    return 1;
  }
  std::printf("all core tests passed\n");
  return 0;
}
