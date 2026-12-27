#pragma once
// Plays the chapel sound on this computer's own speakers or headphones, for someone running the
// broadcast from another room. Separate from what Zoom hears in every way. Always off when ChapelCast
// starts, never plays into VB-CABLE (Zoom would hear it), and if the chosen device disappears it turns
// off instead of moving to another one: headphones being unplugged must not start the speakers.

#include "DeviceChoice.h"

#include <chapelcast/Mixer.h>

#include <QObject>

#include <memory>

class ProgramAudioDevice;
class QAudioSink;

class LocalListen : public QObject {
  Q_OBJECT
 public:
  explicit LocalListen(std::shared_ptr<chapelcast::MonitorFeed> feed, QObject* parent = nullptr);
  ~LocalListen() override;

  // Speakers and headphones, without VB-CABLE.
  static QList<LocalDevice> speakers();

  // An empty device means the Windows default. Switches over if already listening.
  void setDevice(const LocalDevice& device);
  LocalDevice device() const { return wanted_; }

  bool on() const { return sink_ != nullptr; }
  void setOn(bool on);
  // Call about once a second: stops if the device in use has gone.
  void poll();
  QString problem() const { return problem_; }  // why it couldn't start, or stopped

 signals:
  void changed();

 private:
  void open();
  void close();
  void stopLost();

  std::shared_ptr<chapelcast::MonitorFeed> feed_;
  LocalDevice wanted_;
  LocalDevice playing_;
  std::unique_ptr<ProgramAudioDevice> source_;
  QAudioSink* sink_ = nullptr;
  QString problem_;
};
