#pragma once
// The output clock: 30 times a second it builds the program frame (camera, or the
// "We'll be right back" screen when the camera stops), sends it to the virtual camera,
// and hands a small preview to the UI.
//
// Milestone 1 composes on the CPU. Milestone 2 replaces this with the Qt Quick scene compositor
// (fades, sacrament screen) but keeps the same clock/sender structure.

#include "NdiReceiver.h"
#include "VirtualCamera.h"

#include <chapelcast/Audio.h>

#include <QImage>
#include <QObject>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

class OutputEngine : public QObject {
  Q_OBJECT
 public:
  OutputEngine(NdiReceiver* receiver, QObject* parent = nullptr);
  ~OutputEngine() override;

  void start();
  void stop();

  QString cameraStatus() const { return vcamStatus_; }
  bool zoomConnected() const { return zoomConnected_; }

  // How long without video before switching to "We'll be right back".
  static constexpr int kCameraLostMs = 1500;

 signals:
  // Queued to the UI thread.
  void previewReady(const QImage& image);
  void liveSourceChanged(int source);  // chapelcast::LiveSource as int

 private:
  void run();
  void renderStandBy();

  NdiReceiver* receiver_;
  VirtualCamera vcam_;
  QString vcamStatus_;
  std::atomic<bool> zoomConnected_{false};
  std::vector<uint8_t> program_;  // 1920x1080 BGR24
  std::vector<uint8_t> standBy_;  // cached "We'll be right back" frame
  std::thread thread_;
  std::atomic<bool> running_{false};
};
