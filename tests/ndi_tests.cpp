// A pretend NDI camera, for testing without a chapel. Needs the NDI Runtime.
//   ndi_tests                          checks picture, steering and presets against ChapelCast's receiver
//   ndi_tests --source <name> <secs>   just sends a picture, for testing the app
#include "NdiLibrary.h"
#include "NdiReceiver.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

static int g_failed = 0;
#define CHECK(x) \
  do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++g_failed; } } while (0)

class PretendCamera {
 public:
  PretendCamera(const QByteArray& name, bool canMove) {
    const NDIlib_v6* ndi = NdiLibrary::api();
    NDIlib_send_create_t settings;
    settings.p_ndi_name = name.constData();
    send_ = ndi->send_create(&settings);
    if (!send_) return;
    if (canMove) {
      char xml[] = "<ndi_capabilities ntk_ptz=\"true\"/>";
      NDIlib_metadata_frame_t meta;
      meta.p_data = xml;
      ndi->send_add_connection_metadata(send_, &meta);
    }
    thread_ = std::thread([this] { run(); });
  }
  ~PretendCamera() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
    if (send_) NdiLibrary::api()->send_destroy(send_);
  }
  QString name() const {
    const NDIlib_source_t* s = send_ ? NdiLibrary::api()->send_get_source_name(send_) : nullptr;
    return s ? QString::fromUtf8(s->p_ndi_name) : QString();
  }
  QByteArray received() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return received_;
  }

 private:
  void run() {
    const NDIlib_v6* ndi = NdiLibrary::api();
    std::vector<uint8_t> pixels(640 * 360 * 4, 0x80);
    NDIlib_video_frame_v2_t video;
    video.xres = 640;
    video.yres = 360;
    video.FourCC = NDIlib_FourCC_video_type_BGRX;
    video.frame_rate_N = 30;
    video.frame_rate_D = 1;
    video.p_data = pixels.data();
    video.line_stride_in_bytes = 640 * 4;
    while (running_) {
      ndi->send_send_video_v2(send_, &video);  // paced at 30 fps by NDI
      NDIlib_metadata_frame_t meta;
      while (ndi->send_capture(send_, &meta, 0) == NDIlib_frame_type_metadata) {
        {
          std::lock_guard<std::mutex> lock(mutex_);
          received_ += QByteArray(meta.p_data) + '\n';
        }
        ndi->send_free_metadata(send_, &meta);
      }
    }
  }
  NDIlib_send_instance_t send_ = nullptr;
  std::atomic<bool> running_{true};
  std::thread thread_;
  mutable std::mutex mutex_;
  QByteArray received_;
};

template <typename F>
static bool within(int ms, F done) {
  QElapsedTimer t;
  t.start();
  while (!done()) {
    if (t.elapsed() > ms) return false;
    QThread::msleep(50);
  }
  return true;
}

int main(int argc, char* argv[]) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);  // so that a crash doesn't swallow the output
  QCoreApplication app(argc, argv);
  const QStringList args = app.arguments();
  if (!NdiLibrary::load()) {
    std::printf("no NDI Runtime here: nothing tested\n");
    return 0;
  }
  if (args.size() == 4 && args[1] == QLatin1String("--source")) {
    PretendCamera camera(args[2].toUtf8(), true);
    std::printf("sending as %s\n", qPrintable(camera.name()));
    std::fflush(stdout);
    QThread::sleep(args[3].toInt());
    return 0;
  }

  PretendCamera moving("ChapelCast test moving", true), fixed("ChapelCast test fixed", false);
  NdiReceiver receiver(nullptr);
  VideoFrame frame;

  CHECK(receiver.start(moving.name()));
  CHECK(within(15000, [&] { return receiver.latestFrame(frame); }));
  CHECK(frame.width == 640 && frame.height == 360);
  QElapsedTimer t;
  t.start();
  CHECK(within(10000, [&] { return receiver.ptzSupported(); }));
  std::printf("said that it can move after %lld ms\n", static_cast<long long>(t.elapsed()));
  CHECK(receiver.recallPreset(31));
  CHECK(within(5000, [&] { return moving.received().contains("recall_preset"); }));
  std::printf("camera received: %s\n", moving.received().constData());

  // Another building's camera, which can't move.
  CHECK(receiver.start(fixed.name()));
  CHECK(!receiver.ptzSupported());
  frame = {};
  CHECK(within(15000, [&] { return receiver.latestFrame(frame); }));
  QThread::sleep(4);
  CHECK(!receiver.ptzSupported());
  receiver.stop();

  std::printf(g_failed ? "%d check(s) failed\n" : "NDI tests passed\n", g_failed);
  return g_failed ? 1 : 0;
}
