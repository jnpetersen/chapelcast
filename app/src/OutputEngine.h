#pragma once
// The output clock: 30 times a second it builds the program frame, sends it to the virtual camera,
// and hands a small preview to the UI.
//
// What is on air is decided here:
//   * the operator asks for Camera or Sacrament;
//   * if Camera is asked for but its picture has stopped, "We'll be right back" is shown instead,
//     and the camera comes back by itself when its picture returns.
// Every change is a crossfade (video here; audio in ProgramMixer, driven by liveSourceChanged).
//
// Everything is composited on the CPU.

#include "SacramentSource.h"
#include "CameraFeed.h"
#include "VirtualCamera.h"

#include <chapelcast/Audio.h>

#include <QImage>
#include <QObject>

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

class OutputEngine : public QObject {
  Q_OBJECT
 public:
  OutputEngine(SacramentSource* sacrament, QObject* parent = nullptr);
  ~OutputEngine() override;

  void start();
  void stop();

  // Operator's choice: LiveSource::Camera or LiveSource::Sacrament. Any thread.
  void request(chapelcast::LiveSource source) { requested_ = static_cast<int>(source); }
  chapelcast::LiveSource requested() const { return static_cast<chapelcast::LiveSource>(requested_.load()); }
  // Which camera is "the camera". Must outlive the engine. Any thread.
  void setCamera(CameraFeed* camera) { camera_ = camera; }
  void setFadeMs(int ms) { fadeMs_ = ms; }
  // UI thread: text of the "We'll be right back" screen.
  void setStandbyText(const QString& text);

  QString cameraStatus() const { return vcamStatus_; }
  bool cameraOpen() const { return vcamOpen_; }
  bool zoomConnected() const { return zoomConnected_; }

  // How long without video before switching to "We'll be right back".
  static constexpr int kCameraLostMs = 1500;

 signals:
  // Queued to the UI thread.
  void previewReady(const QImage& image);
  // The selected camera's own picture, whether or not it is on air (black if it has stopped), so
  // the operator can check the shot during the sacrament before switching back.
  void cameraPreviewReady(const QImage& image);
  void liveSourceChanged(int source);  // chapelcast::LiveSource as int: what is (fading) on air

 private:
  void run();
  static std::vector<uint8_t> renderSlate(const QString& text, const QColor& background);
  void renderSource(chapelcast::LiveSource source, std::vector<uint8_t>& out);
  bool updateCamera();  // pulls the newest camera frame into cameraBgr_; returns false if stale

  std::atomic<CameraFeed*> camera_{nullptr};
  SacramentSource* sacrament_;
  VirtualCamera vcam_;
  QString vcamStatus_;
  bool vcamOpen_ = false;
  std::atomic<bool> zoomConnected_{false};
  std::atomic<int> requested_{static_cast<int>(chapelcast::LiveSource::Camera)};
  std::atomic<int> fadeMs_{750};

  // Output-thread state.
  VideoFrame cameraFrame_;
  std::vector<uint8_t> cameraBgr_;   // last camera picture, 1920x1080 BGR24
  std::mutex standByMutex_;
  std::vector<uint8_t> standBy_;     // "We'll be right back" (guarded by standByMutex_)
  int64_t sacramentStartMs_ = 0;     // output-thread clock when the sacrament screen went on air
  std::vector<uint8_t> from_;        // snapshot of the program at the start of a fade
  std::vector<uint8_t> to_;          // the incoming source
  std::vector<uint8_t> program_;     // what is sent

  std::thread thread_;
  std::atomic<bool> running_{false};
};
