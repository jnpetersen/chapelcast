#pragma once
// Only one ChapelCast per person at a time: two would compete for the camera, the sound and Zoom's webcam.

#include <QLocalServer>
#include <QObject>

class SingleInstance : public QObject {
  Q_OBJECT
 public:
  explicit SingleInstance(const QString& name, QObject* parent = nullptr);

  // True: we are the only one. False: another copy is open, and it has been asked to show itself.
  // A copy that is just closing, or doesn't answer, is waited for up to `patienceMs`.
  bool claim(int patienceMs = 8000);

 signals:
  void showRequested();  // someone tried to open a second copy

 private:
  void answer();
  QString name_;
  QLocalServer server_;
};
