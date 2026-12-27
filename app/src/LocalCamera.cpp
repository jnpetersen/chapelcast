#include "LocalCamera.h"

#include "AudioDevices.h"
#include "QtMedia.h"

#include <QAudioBuffer>
#include <QAudioSource>
#include <QCamera>
#include <QLoggingCategory>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QVideoSink>

Q_LOGGING_CATEGORY(lcCamera, "chapelcast.camera")

namespace {
constexpr int kRetryMs = 6000;  // cameras can take several seconds to send their first picture

LocalDevice describe(const QCameraDevice& d) { return {QString::fromUtf8(d.id()), d.description()}; }
LocalDevice describe(const QAudioDevice& d) { return {QString::fromUtf8(d.id()), d.description()}; }

QCameraFormat bestFormat(const QCameraDevice& device) {
  QList<QCameraFormat> formats;
  QList<CameraMode> modes;
  for (const QCameraFormat& f : device.videoFormats()) {
    if (f.pixelFormat() == QVideoFrameFormat::Format_Invalid) continue;
    formats << f;
    modes << CameraMode{f.resolution().width(), f.resolution().height(), f.maxFrameRate(),
                        f.pixelFormat() == QVideoFrameFormat::Format_Jpeg};
  }
  const int i = DeviceChoice::bestMode(modes);
  return i < 0 ? QCameraFormat() : formats[i];
}
}  // namespace

LocalCamera::LocalCamera(std::shared_ptr<chapelcast::AudioRing> audio, QObject* parent)
    : QObject(parent), audio_(std::move(audio)) {
  converter_ = std::thread([this] { convertFrames(); });
}

LocalCamera::~LocalCamera() {
  stop();
  {
    std::lock_guard<std::mutex> lock(mailMutex_);
    quit_ = true;
  }
  mailReady_.notify_all();
  converter_.join();
}

QList<LocalDevice> LocalCamera::cameras() {
  QList<LocalDevice> list;
  for (const QCameraDevice& d : QMediaDevices::videoInputs())
    if (!DeviceChoice::isOurOwn(d.description())) list << describe(d);
  return list;
}

QList<LocalDevice> LocalCamera::microphones() {
  QList<LocalDevice> list;
  for (const QAudioDevice& d : currentAudioInputs())
    if (!DeviceChoice::isOurOwn(d.description())) list << describe(d);
  return list;
}

// ---- picture ----------------------------------------------------------------------------------

void LocalCamera::start(const LocalDevice& camera) {
  stop();
  running_ = true;
  wanted_ = camera;
  device_ = {};
  openCamera();
}

void LocalCamera::stop() {
  if (!running_) return;
  closeCamera();
  closeMicrophone();
  running_ = false;
  wanted_ = {};
  wantedMic_ = {};
}

void LocalCamera::openCamera() {
  closeCamera();
  sinceOpen_.start();
  const QList<QCameraDevice> devices = QMediaDevices::videoInputs();
  QList<LocalDevice> list;
  for (const QCameraDevice& d : devices) list << describe(d);
  const int i = DeviceChoice::find(list, wanted_.id, wanted_.name);
  if (i >= 0) device_ = devices[i];
  if (device_.isNull()) return;

  session_ = new QMediaCaptureSession(this);
  sink_ = new QVideoSink(this);
  camera_ = new QCamera(device_, this);
  const QCameraFormat format = bestFormat(device_);
  if (!format.isNull()) camera_->setCameraFormat(format);
  connect(camera_, &QCamera::errorOccurred, this,
          [](QCamera::Error, const QString& message) { qCWarning(lcCamera) << "camera problem:" << message; });
  connect(sink_, &QVideoSink::videoFrameChanged, this, &LocalCamera::onFrame);
  session_->setCamera(camera_);
  session_->setVideoSink(sink_);
  camera_->start();
  qCInfo(lcCamera) << "opening" << device_.description() << format.resolution() << format.maxFrameRate() << "fps"
                   << QVideoFrameFormat::pixelFormatToString(format.pixelFormat());
}

void LocalCamera::closeCamera() {
  if (camera_) {
    camera_->disconnect(this);
    sink_->disconnect(this);
    camera_->stop();
    delete session_;
    delete camera_;
    delete sink_;
    session_ = nullptr;
    camera_ = nullptr;
    sink_ = nullptr;
  }
  {
    std::lock_guard<std::mutex> lock(mailMutex_);
    mail_ = {};
    ++generation_;
  }
  lastVideoNs_ = 0;
}

void LocalCamera::onFrame(const QVideoFrame& frame) {
  if (!frame.isValid()) return;
  {
    std::lock_guard<std::mutex> lock(mailMutex_);
    mail_ = frame;
  }
  mailReady_.notify_one();
}

void LocalCamera::convertFrames() {
  VideoFrame converted;
  while (true) {
    QVideoFrame frame;
    uint64_t generation;
    {
      std::unique_lock<std::mutex> lock(mailMutex_);
      mailReady_.wait(lock, [this] { return quit_ || mail_.isValid(); });
      if (quit_) return;
      std::swap(frame, mail_);
      generation = generation_;
    }
    if (!toBgrx(frame, converted)) continue;
    std::lock_guard<std::mutex> mailLock(mailMutex_);
    if (generation != generation_) continue;  // the camera was changed meanwhile
    std::lock_guard<std::mutex> lock(frameMutex_);
    converted.seq = frame_.seq + 1;
    std::swap(frame_, converted);
    lastVideoNs_ = steadyNowNs();
  }
}

bool LocalCamera::latestFrame(VideoFrame& out) const {
  std::lock_guard<std::mutex> lock(frameMutex_);
  if (frame_.seq == out.seq || frame_.data.empty()) return false;
  out = frame_;  // reuses out's capacity
  return true;
}

int64_t LocalCamera::msSinceLastVideo() const {
  const int64_t last = lastVideoNs_;
  return last == 0 ? INT64_MAX / 2 : (steadyNowNs() - last) / 1000000;
}

// ---- sound ------------------------------------------------------------------------------------

void LocalCamera::setMicrophone(const LocalDevice& microphone) {
  closeMicrophone();
  wantedMic_ = microphone;
  openMicrophone();
}

void LocalCamera::openMicrophone() {
  closeMicrophone();
  sinceMicOpen_.start();
  if (!running_ || wantedMic_ == LocalDevice{}) return;
  const QList<QAudioDevice> devices = currentAudioInputs();
  QList<LocalDevice> list;
  for (const QAudioDevice& d : devices) list << describe(d);
  const int i = DeviceChoice::find(list, wantedMic_.id, wantedMic_.name);
  if (i < 0) return;

  soundFormat_.setSampleRate(chapelcast::kSampleRate);
  soundFormat_.setChannelCount(chapelcast::kChannels);
  soundFormat_.setSampleFormat(QAudioFormat::Float);
  if (!devices[i].isFormatSupported(soundFormat_)) soundFormat_ = devices[i].preferredFormat();
  source_ = new QAudioSource(devices[i], soundFormat_, this);
#if defined(_WIN32)
  source_->setBufferSize(soundFormat_.bytesForDuration(200000));  // room for a busy moment
#else
  source_->setBufferSize(soundFormat_.bytesForDuration(20000));  // here it's the size of each delivery
#endif
  sound_ = source_->start();
  if (!sound_ || source_->error() != QAudio::NoError) {
    qCWarning(lcCamera) << "can't open microphone" << devices[i].description() << source_->error();
    closeMicrophone();
    return;
  }
  connect(sound_, &QIODevice::readyRead, this, &LocalCamera::readSound);
  qCInfo(lcCamera) << "sound from" << devices[i].description() << soundFormat_;
}

void LocalCamera::closeMicrophone() {
  if (source_) {
    if (sound_) sound_->disconnect(this);
    source_->stop();
    delete source_;
    source_ = nullptr;
    sound_ = nullptr;
  }
  leftover_.clear();
  lastSoundNs_ = 0;
}

void LocalCamera::readSound() {
  if (!sound_) return;
  leftover_ += sound_->readAll();
  const qsizetype whole = leftover_.size() - leftover_.size() % soundFormat_.bytesPerFrame();
  if (whole <= 0) return;
  converted_.clear();
  appendStereo48k(QAudioBuffer(leftover_.left(whole), soundFormat_), converted_);
  leftover_.remove(0, whole);
  if (audio_) audio_->write(converted_.data(), converted_.size() / chapelcast::kChannels);
  lastSoundNs_ = steadyNowNs();
}

bool LocalCamera::hearing() const { return lastSoundNs_ != 0 && steadyNowNs() - lastSoundNs_ < 2'000'000'000; }

void LocalCamera::poll() {
  if (!running_) return;
  if (msSinceLastVideo() > kRetryMs && sinceOpen_.elapsed() > kRetryMs) {
    if (camera_) qCInfo(lcCamera) << "no picture from" << wanted_.name << "- trying again";
    openCamera();
  }
  if (wantedMic_ != LocalDevice{} && !hearing() && sinceMicOpen_.elapsed() > kRetryMs) openMicrophone();
}
