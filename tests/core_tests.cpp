// Minimal self-contained tests for chapelcast_core (no test framework dependency).
#include <chapelcast/Blur.h>
#include <chapelcast/Audio.h>
#include <chapelcast/Mixer.h>
#include <chapelcast/Presets.h>
#include <chapelcast/Slideshow.h>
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

static void testBlend() {
  uint8_t a[4] = {0, 100, 200, 255};
  uint8_t b[4] = {255, 100, 0, 0};
  uint8_t o[4];
  blendBytes(a, b, o, 4, 0.0f);
  CHECK(o[0] == 0 && o[3] == 255);
  blendBytes(a, b, o, 4, 1.0f);
  CHECK(o[0] == 255 && o[2] == 0);
  blendBytes(a, b, o, 4, 0.5f);
  CHECK(o[0] == 127 && o[1] == 100 && o[2] == 100);
  blendBytes(a, b, a, 4, 2.0f);  // clamped, in place
  CHECK(a[0] == 255 && a[3] == 0);
}

static void testPresets() {
  CHECK(presetNumberFor(1, 0, false) == 1);
  CHECK(presetNumberFor(1, 8, false) == 9);
  CHECK(presetNumberFor(31, 8, false) == 39);
  CHECK(presetNumberFor(1, 0, true) == 0);
  CHECK(presetNumberFor(31, 0, true) == 30);
  CHECK(presetNumberFor(95, 8, false) == 99);  // clamped to NDI range
  CHECK(presetNumberFor(0, 0, true) == 0);
}

// Runs the mixer for `ms` milliseconds with constant inputs; returns the last output sample (left).
static float runMixer(ProgramMixer& m, AudioRing& cam, AudioRing& media, float camLevel, float mediaLevel, int ms) {
  const size_t block = 480;  // 10 ms
  std::vector<float> c(block * 2, camLevel), d(block * 2, mediaLevel), out(block * 2);
  float last = 0;
  for (int t = 0; t < ms; t += 10) {
    cam.write(c.data(), block);
    media.write(d.data(), block);
    m.render(out.data(), block);
    last = out[block * 2 - 2];
  }
  return last;
}

static void testMixer() {
  auto cam = std::make_shared<AudioRing>(48000);
  auto media = std::make_shared<AudioRing>(48000);
  ProgramMixer m(cam, media);

  // Nothing live yet: silence even though both sources have audio.
  CHECK_NEAR(runMixer(m, *cam, *media, 0.5f, 0.25f, 100), 0.0f, 1e-6f);

  // Camera live: camera audio only.
  m.setLive(LiveSource::Camera);
  CHECK_NEAR(runMixer(m, *cam, *media, 0.5f, 0.25f, 1000), 0.5f, 1e-4f);

  // Sacrament: after the fade, ONLY media audio. Camera audio must be exactly zero.
  m.setLive(LiveSource::Sacrament);
  float mid = runMixer(m, *cam, *media, 0.5f, 0.25f, 300);
  CHECK(mid > 0.25f && mid < 0.5f);  // mid-crossfade
  CHECK_NEAR(runMixer(m, *cam, *media, 0.5f, 0.25f, 1000), 0.25f, 1e-4f);
  CHECK(m.cameraGain() == 0.0f);

  // Sacrament media missing/failed: silence, never camera audio as a fallback.
  CHECK(runMixer(m, *cam, *media, 0.5f, 0.0f, 500) == 0.0f);

  // Mute silences everything quickly.
  m.setMuted(true);
  CHECK(runMixer(m, *cam, *media, 0.5f, 0.25f, 100) == 0.0f);
  m.setMuted(false);

  // Back to camera: media fades out slowly (2 s), camera fades in.
  m.setLive(LiveSource::Camera);
  runMixer(m, *cam, *media, 0.0f, 0.25f, 1000);
  CHECK(m.mediaGain() > 0.0f);  // still fading out after 1 s
  runMixer(m, *cam, *media, 0.0f, 0.25f, 1500);
  CHECK(m.mediaGain() == 0.0f);

  // Stand-by ("We'll be right back"): silence.
  m.setLive(LiveSource::StandBy);
  CHECK(runMixer(m, *cam, *media, 0.5f, 0.25f, 3000) == 0.0f);
}

static void testMonitor() {
  auto cam = std::make_shared<AudioRing>(kSampleRate);
  auto media = std::make_shared<AudioRing>(kSampleRate);
  auto monitor = std::make_shared<MonitorFeed>();
  ProgramMixer m(cam, media);
  m.setMonitor(monitor);
  const size_t block = 480;
  std::vector<float> in(block * 2, 0.5f), zoom(block * 2), here(block * 2);
  float zoomPeak = 0, herePeak = 0;
  int hereSilent = 0;
  const auto run = [&](int blocks) {
    zoomPeak = herePeak = 0;
    hereSilent = 0;
    for (int i = 0; i < blocks; ++i) {
      cam->write(in.data(), block);
      m.render(zoom.data(), block);
      monitor->render(here.data(), block);
      zoomPeak = std::max(zoomPeak, peakLevel(zoom.data(), block));
      const float p = peakLevel(here.data(), block);
      herePeak = std::max(herePeak, p);
      hereSilent += p == 0.0f;
    }
  };
  m.setLive(LiveSource::Camera);
  run(200);
  CHECK(herePeak == 0.0f && zoomPeak > 0.4f);  // off by default; Zoom unaffected
  monitor->setOn(true);
  run(200);
  CHECK_NEAR(herePeak, 0.5f, 1e-6f);
  CHECK(hereSilent < 15 && zoomPeak > 0.4f);  // starts after ~100 ms, then no gaps
  m.setMuted(true);
  run(100);
  run(100);
  CHECK(herePeak > 0.4f && zoomPeak == 0.0f);  // Mute is for Zoom only
  m.setMuted(false);
  m.setLive(LiveSource::Sacrament);
  run(100);
  run(100);
  CHECK(herePeak > 0.4f && zoomPeak == 0.0f);  // the prayer is heard here, never on Zoom
  monitor->setOn(false);
  m.setLive(LiveSource::Camera);
  run(200);
  CHECK(herePeak == 0.0f && zoomPeak > 0.4f);
}

static void testInterleavedToStereo() {
  std::vector<float> out;
  float mono[3] = {0.1f, 0.2f, 0.3f};
  interleavedToStereo48k(mono, 1, 3, 48000, out);
  CHECK(out.size() == 6 && out[0] == 0.1f && out[1] == 0.1f && out[5] == 0.3f);
  out.clear();
  float six[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};  // 5.1, 2 frames
  interleavedToStereo48k(six, 6, 2, 48000, out);
  CHECK(out.size() == 4 && out[0] == 1 && out[1] == 2 && out[2] == 7 && out[3] == 8);
  out.clear();
  std::vector<float> st(441 * 2, 0.5f);  // 44.1k -> 48k
  interleavedToStereo48k(st.data(), 2, 441, 44100, out);
  CHECK(out.size() == 480 * 2);
}

static void testSlideshow() {
  // One image: never fades.
  auto p = slideAt(999999, 1, 20000, 2000);
  CHECK(p.index == 0 && p.next == 0 && p.blend == 0.0f);
  // Three images, 20 s each, 2 s fade at the end of each hold.
  p = slideAt(0, 3, 20000, 2000);
  CHECK(p.index == 0 && p.next == 0);
  p = slideAt(17999, 3, 20000, 2000);
  CHECK(p.index == 0 && p.next == 0);
  p = slideAt(19000, 3, 20000, 2000);
  CHECK(p.index == 0 && p.next == 1);
  CHECK_NEAR(p.blend, 0.5f, 1e-6f);
  p = slideAt(20000, 3, 20000, 2000);
  CHECK(p.index == 1 && p.next == 1 && p.blend == 0.0f);
  p = slideAt(59000, 3, 20000, 2000);  // last image fades back to the first
  CHECK(p.index == 2 && p.next == 0);
  p = slideAt(60000 + 5000, 3, 20000, 2000);  // looped
  CHECK(p.index == 0 && p.next == 0);
  // Fade longer than hold is clamped; no fade means hard cuts.
  p = slideAt(500, 2, 1000, 5000);
  CHECK(p.index == 0 && p.next == 1);
  p = slideAt(999, 2, 1000, 0);
  CHECK(p.index == 0 && p.next == 0);
  CHECK(slideAt(-5, 2, 1000, 100).index == 0);
  CHECK(slideAt(100, 0, 1000, 100).index == 0);
}

static void testBlurAlpha() {
  std::vector<uint8_t> img(41 * 31, 0);
  img[15 * 41 + 20] = 255;
  for (int y = 13; y <= 17; ++y)
    for (int x = 18; x <= 22; ++x) img[y * 41 + x] = 255;
  blurAlpha(img.data(), 41, 31, 41, 6);
  CHECK(img[15 * 41 + 20] > 20 && img[15 * 41 + 20] < 255);           // softened
  CHECK(img[15 * 41 + 25] > 0 && img[15 * 41 + 25] < img[15 * 41 + 20]);  // spread outwards
  CHECK(img[15 * 41 + 15] == img[15 * 41 + 25]);                      // symmetric
  CHECK(img[0] == 0);
  std::vector<uint8_t> one = {200};
  blurAlpha(one.data(), 1, 1, 1, 8);  // must not read outside
  blurAlpha(one.data(), 0, 0, 0, 8);
}

int main() {
  testBlurAlpha();
  testSlideshow();
  testBlend();
  testPresets();
  testMixer();
  testMonitor();
  testInterleavedToStereo();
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
