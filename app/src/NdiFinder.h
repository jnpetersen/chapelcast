#pragma once
// Watches the network for NDI sources on a background thread.

#include <QObject>
#include <QStringList>

#include <atomic>
#include <thread>

class NdiFinder : public QObject {
  Q_OBJECT
 public:
  explicit NdiFinder(QObject* parent = nullptr);
  ~NdiFinder() override;

  void start();
  void stop();

 signals:
  // Emitted (from the finder thread; use queued connections) whenever the list changes.
  void sourcesChanged(const QStringList& names);

 private:
  void run();
  std::thread thread_;
  std::atomic<bool> running_{false};
};
