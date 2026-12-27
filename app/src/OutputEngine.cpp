#include "OutputEngine.h"

#include <chapelcast/VideoConvert.h>

#include <QColor>
#include <QFont>
#include <QLoggingCategory>
#include <QPainter>

#include <chrono>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(lcVcam)

using namespace chapelcast;

namespace {
const char* sourceName(LiveSource s) {
  switch (s) {
    case LiveSource::Camera: return "camera";
    case LiveSource::Sacrament: return "sacrament screen";
    case LiveSource::StandBy: return "stand-by screen (camera lost)";
  }
  return "?";
}
}  // namespace

OutputEngine::OutputEngine(SacramentSource* sacrament, QObject* parent)
    : QObject(parent), sacrament_(sacrament) {
  const size_t bytes = static_cast<size_t>(kOutputWidth) * kOutputHeight * 3;
  cameraBgr_.assign(bytes, 0);
  from_.assign(bytes, 0);
  to_.assign(bytes, 0);
  program_.assign(bytes, 0);
  standBy_ = renderSlate(QStringLiteral("We\u2019ll be right back"), QColor(0x2A, 0x2F, 0x36));
}

void OutputEngine::setStandbyText(const QString& text) {
  auto slate = renderSlate(text, QColor(0x2A, 0x2F, 0x36));
  std::lock_guard<std::mutex> lock(standByMutex_);
  standBy_ = std::move(slate);
}

OutputEngine::~OutputEngine() { stop(); }

std::vector<uint8_t> OutputEngine::renderSlate(const QString& text, const QColor& background) {
  QImage img(kOutputWidth, kOutputHeight, QImage::Format_RGB888);
  img.fill(background);
  QPainter p(&img);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::TextAntialiasing);
  QFont f(QStringLiteral("Segoe UI"));
  f.setPixelSize(84);
  f.setBold(true);
  p.setFont(f);
  p.setPen(Qt::white);
  p.drawText(img.rect().adjusted(120, 0, -120, 0), Qt::AlignCenter | Qt::TextWordWrap, text);
  p.end();
  std::vector<uint8_t> out(static_cast<size_t>(kOutputWidth) * kOutputHeight * 3);
  for (int y = 0; y < kOutputHeight; ++y) {  // RGB888 -> BGR24
    const uchar* s = img.constScanLine(y);
    uint8_t* d = &out[static_cast<size_t>(y) * kOutputWidth * 3];
    for (int x = 0; x < kOutputWidth; ++x) {
      d[x * 3 + 0] = s[x * 3 + 2];
      d[x * 3 + 1] = s[x * 3 + 1];
      d[x * 3 + 2] = s[x * 3 + 0];
    }
  }
  return out;
}

void OutputEngine::start() {
  if (running_) return;
  vcamOpen_ = vcam_.open(kOutputWidth, kOutputHeight);
  vcamStatus_ = vcam_.status();
  running_ = true;
  thread_ = std::thread([this] { run(); });
}

void OutputEngine::stop() {
  running_ = false;
  if (thread_.joinable()) thread_.join();
  vcam_.close();
}

bool OutputEngine::updateCamera() {
  CameraFeed* camera = camera_;
  if (!camera) return false;
  if (camera->latestFrame(cameraFrame_))
    bgraToBgr24Fit(cameraFrame_.data.data(), cameraFrame_.width, cameraFrame_.height, cameraFrame_.stride,
                   cameraBgr_.data(), kOutputWidth, kOutputHeight);
  return camera->msSinceLastVideo() < kCameraLostMs;
}

void OutputEngine::renderSource(LiveSource source, std::vector<uint8_t>& out) {
  switch (source) {
    case LiveSource::Camera:
      updateCamera();
      std::memcpy(out.data(), cameraBgr_.data(), out.size());
      break;
    case LiveSource::Sacrament: {
      const int64_t nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now().time_since_epoch()).count();
      sacrament_->render(nowMs - sacramentStartMs_, out);
      break;
    }
    case LiveSource::StandBy: {
      std::lock_guard<std::mutex> lock(standByMutex_);
      std::memcpy(out.data(), standBy_.data(), out.size());
      break;
    }
  }
}

void OutputEngine::run() {
  using clock = std::chrono::steady_clock;
  const auto period = std::chrono::nanoseconds(1'000'000'000LL / kOutputFps);
  auto next = clock::now();
  LiveSource current = LiveSource::StandBy;
  bool first = true;
  auto fadeStart = clock::now();
  int tick = 0;

  while (running_) {
    const CameraFeed* camera = camera_;
    const bool cameraFresh = camera && camera->msSinceLastVideo() < kCameraLostMs;
    const LiveSource want = requested() == LiveSource::Sacrament
                                ? LiveSource::Sacrament
                                : (cameraFresh ? LiveSource::Camera : LiveSource::StandBy);
    if (first || want != current) {
      std::memcpy(from_.data(), program_.data(), program_.size());  // fade from whatever was on air
      current = want;
      fadeStart = clock::now();
      if (current == LiveSource::Sacrament)
        sacramentStartMs_ = std::chrono::duration_cast<std::chrono::milliseconds>(fadeStart.time_since_epoch()).count();
      first = false;
      qCInfo(lcVcam) << "on air:" << sourceName(current);
      emit liveSourceChanged(static_cast<int>(current));
    }

    renderSource(current, to_);
    const double elapsedMs = std::chrono::duration<double, std::milli>(clock::now() - fadeStart).count();
    const int fadeMs = fadeMs_;
    const float t = fadeMs <= 0 ? 1.0f : static_cast<float>(elapsedMs / fadeMs);
    blendBytes(from_.data(), to_.data(), program_.data(), program_.size(), t);

    vcam_.send(program_.data());

    if (++tick % 3 == 0) {  // 10 fps preview is plenty for the operator
      const QImage full(program_.data(), kOutputWidth, kOutputHeight, kOutputWidth * 3, QImage::Format_BGR888);
      emit previewReady(full.scaled(640, 360, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                            .convertToFormat(QImage::Format_RGB32));
      zoomConnected_ = vcam_.isConnected();

      // Camera preview: same picture as the program when the camera is on air, otherwise the
      // camera's live picture off air. Black when the camera has stopped, never a frozen frame.
      QImage cam(480, 270, QImage::Format_RGB32);
      if (updateCamera()) {
        const QImage full(cameraBgr_.data(), kOutputWidth, kOutputHeight, kOutputWidth * 3, QImage::Format_BGR888);
        cam = full.scaled(480, 270, Qt::IgnoreAspectRatio, Qt::FastTransformation).convertToFormat(QImage::Format_RGB32);
      } else {
        cam.fill(Qt::black);
      }
      emit cameraPreviewReady(cam);
    }

    next += period;
    const auto now = clock::now();
    if (next < now - period * 3) next = now;  // fell far behind (e.g. machine asleep): resync
    std::this_thread::sleep_until(next);
  }
}
