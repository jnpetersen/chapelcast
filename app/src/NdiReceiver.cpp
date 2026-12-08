#include "NdiReceiver.h"

#include "NdiLibrary.h"

#include <QLoggingCategory>

#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(lcNdi)

namespace {
int64_t nowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
}  // namespace

NdiReceiver::NdiReceiver(std::shared_ptr<chapelcast::AudioRing> audio) : audio_(std::move(audio)) {}

NdiReceiver::~NdiReceiver() { stop(); }

QString NdiReceiver::sourceName() const {
  std::lock_guard<std::mutex> lock(recvMutex_);
  return sourceName_;
}

bool NdiReceiver::start(const QString& sourceName) {
  stop();
  if (!NdiLibrary::load()) return false;
  const NDIlib_v6* ndi = NdiLibrary::api();

  const QByteArray name = sourceName.toUtf8();
  NDIlib_recv_create_v3_t settings;
  settings.source_to_connect_to.p_ndi_name = name.constData();
  settings.source_to_connect_to.p_url_address = nullptr;
  settings.color_format = NDIlib_recv_color_format_BGRX_BGRA;
  settings.bandwidth = NDIlib_recv_bandwidth_highest;
  settings.allow_video_fields = false;
  settings.p_ndi_recv_name = "ChapelCast";

  NDIlib_recv_instance_t recv = ndi->recv_create_v3(&settings);
  if (!recv) {
    qCWarning(lcNdi) << "could not create receiver for" << sourceName;
    return false;
  }
  {
    std::lock_guard<std::mutex> lock(recvMutex_);
    recv_ = recv;
    sourceName_ = sourceName;
  }
  ptzSupported_ = false;
  lastVideoNs_ = 0;
  if (audio_) audio_->clear();
  running_ = true;
  thread_ = std::thread([this] { run(); });
  qCInfo(lcNdi) << "receiving" << sourceName;
  return true;
}

void NdiReceiver::stop() {
  running_ = false;
  if (thread_.joinable()) thread_.join();
  std::lock_guard<std::mutex> lock(recvMutex_);
  if (recv_) {
    NdiLibrary::api()->recv_destroy(static_cast<NDIlib_recv_instance_t>(recv_));
    recv_ = nullptr;
    qCInfo(lcNdi) << "stopped receiving" << sourceName_;
  }
  sourceName_.clear();
  ptzSupported_ = false;
}

void NdiReceiver::run() {
  const NDIlib_v6* ndi = NdiLibrary::api();
  auto recv = static_cast<NDIlib_recv_instance_t>(recv_);
  std::vector<float> converted;
  bool loggedFormat = false;

  while (running_) {
    NDIlib_video_frame_v2_t video;
    NDIlib_audio_frame_v3_t audio;
    NDIlib_metadata_frame_t meta;
    switch (ndi->recv_capture_v3(recv, &video, &audio, &meta, 100)) {
      case NDIlib_frame_type_video: {
        const bool bgr32 = video.FourCC == NDIlib_FourCC_video_type_BGRX ||
                           video.FourCC == NDIlib_FourCC_video_type_BGRA;
        if (!loggedFormat) {
          qCInfo(lcNdi) << "video" << video.xres << "x" << video.yres << "@" << video.frame_rate_N << "/"
                        << video.frame_rate_D << "fourcc" << Qt::hex << static_cast<uint32_t>(video.FourCC);
          loggedFormat = true;
        }
        if (bgr32 && video.p_data && video.xres > 0 && video.yres > 0) {
          std::lock_guard<std::mutex> lock(frameMutex_);
          frame_.width = video.xres;
          frame_.height = video.yres;
          frame_.stride = video.line_stride_in_bytes;
          const size_t bytes = static_cast<size_t>(video.line_stride_in_bytes) * video.yres;
          frame_.data.resize(bytes);
          std::memcpy(frame_.data.data(), video.p_data, bytes);
          ++frame_.seq;
          lastVideoNs_ = nowNs();
        }
        ndi->recv_free_video_v2(recv, &video);
        break;
      }
      case NDIlib_frame_type_audio: {
        if (audio_ && audio.FourCC == NDIlib_FourCC_audio_type_FLTP) {
          converted.clear();
          chapelcast::planarToStereo48k(reinterpret_cast<const float*>(audio.p_data), audio.no_channels,
                                        audio.no_samples, audio.channel_stride_in_bytes, audio.sample_rate,
                                        converted);
          audio_->write(converted.data(), converted.size() / chapelcast::kChannels);
        }
        ndi->recv_free_audio_v3(recv, &audio);
        break;
      }
      case NDIlib_frame_type_metadata:
        ndi->recv_free_metadata(recv, &meta);
        break;
      case NDIlib_frame_type_status_change:
        if (!ptzSupported_ && ndi->recv_ptz_is_supported(recv)) {
          ptzSupported_ = true;
          qCInfo(lcNdi) << "camera supports PTZ over NDI";
        }
        break;
      default:
        break;
    }
  }
}

bool NdiReceiver::latestFrame(VideoFrame& out) const {
  std::lock_guard<std::mutex> lock(frameMutex_);
  if (frame_.seq == out.seq || frame_.data.empty()) return false;
  out.width = frame_.width;
  out.height = frame_.height;
  out.stride = frame_.stride;
  out.data = frame_.data;  // reuses out's capacity
  out.seq = frame_.seq;
  return true;
}

int64_t NdiReceiver::msSinceLastVideo() const {
  const int64_t last = lastVideoNs_;
  if (last == 0) return INT64_MAX / 2;
  return (nowNs() - last) / 1000000;
}

bool NdiReceiver::recallPreset(int preset, float speed) {
  std::lock_guard<std::mutex> lock(recvMutex_);
  if (!recv_ || preset < 0 || preset > 99) return false;
  const bool ok = NdiLibrary::api()->recv_ptz_recall_preset(static_cast<NDIlib_recv_instance_t>(recv_), preset, speed);
  qCInfo(lcNdi) << "recall preset" << preset << (ok ? "sent" : "failed");
  return ok;
}
