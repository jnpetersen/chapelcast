#include "OutputEngine.h"

#include <chapelcast/VideoConvert.h>

#include <QFont>
#include <QLoggingCategory>
#include <QPainter>

#include <chrono>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(lcVcam)

using namespace chapelcast;

OutputEngine::OutputEngine(NdiReceiver* receiver, QObject* parent) : QObject(parent), receiver_(receiver) {
  program_.assign(static_cast<size_t>(kOutputWidth) * kOutputHeight * 3, 0);
  renderStandBy();
}

OutputEngine::~OutputEngine() { stop(); }

void OutputEngine::renderStandBy() {
  // Placeholder look until the STS-provided background arrives in milestone 3.
  QImage img(kOutputWidth, kOutputHeight, QImage::Format_RGB888);
  img.fill(QColor(0x2A, 0x2F, 0x36));
  QPainter p(&img);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::TextAntialiasing);
  QFont f(QStringLiteral("Segoe UI"));
  f.setPixelSize(96);
  f.setBold(true);
  p.setFont(f);
  p.setPen(Qt::white);
  p.drawText(img.rect(), Qt::AlignCenter, QStringLiteral("We’ll be right back"));
  p.end();
  // RGB888 -> BGR24
  standBy_.resize(static_cast<size_t>(kOutputWidth) * kOutputHeight * 3);
  for (int y = 0; y < kOutputHeight; ++y) {
    const uchar* s = img.constScanLine(y);
    uint8_t* d = &standBy_[static_cast<size_t>(y) * kOutputWidth * 3];
    for (int x = 0; x < kOutputWidth; ++x) {
      d[x * 3 + 0] = s[x * 3 + 2];
      d[x * 3 + 1] = s[x * 3 + 1];
      d[x * 3 + 2] = s[x * 3 + 0];
    }
  }
}

void OutputEngine::start() {
  if (running_) return;
  vcam_.open(kOutputWidth, kOutputHeight);
  vcamStatus_ = vcam_.status();
  running_ = true;
  thread_ = std::thread([this] { run(); });
}

void OutputEngine::stop() {
  running_ = false;
  if (thread_.joinable()) thread_.join();
  vcam_.close();
}

void OutputEngine::run() {
  using clock = std::chrono::steady_clock;
  const auto period = std::chrono::nanoseconds(1'000'000'000LL / kOutputFps);
  auto next = clock::now();
  VideoFrame frame;
  int live = -1;
  int tick = 0;

  while (running_) {
    const bool cameraFresh = receiver_->msSinceLastVideo() < kCameraLostMs;
    if (cameraFresh) {
      if (receiver_->latestFrame(frame)) {
        bgraToBgr24Fit(frame.data.data(), frame.width, frame.height, frame.stride, program_.data(),
                       kOutputWidth, kOutputHeight);
      }
    } else {
      std::memcpy(program_.data(), standBy_.data(), program_.size());
    }

    const int nowLive = static_cast<int>(cameraFresh ? LiveSource::Camera : LiveSource::StandBy);
    if (nowLive != live) {
      live = nowLive;
      qCInfo(lcVcam) << (cameraFresh ? "camera is live" : "camera lost: showing stand-by screen");
      emit liveSourceChanged(live);
    }

    vcam_.send(program_.data());

    if (++tick % 3 == 0) {  // 10 fps preview is plenty for the operator
      const QImage full(program_.data(), kOutputWidth, kOutputHeight, kOutputWidth * 3, QImage::Format_BGR888);
      emit previewReady(full.scaled(640, 360, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                            .convertToFormat(QImage::Format_RGB32));
      zoomConnected_ = vcam_.isConnected();
    }

    next += period;
    const auto now = clock::now();
    if (next < now - period * 3) next = now;  // fell far behind (e.g. machine asleep): resync
    std::this_thread::sleep_until(next);
  }
}
