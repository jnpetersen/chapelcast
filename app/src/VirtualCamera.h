#pragma once
// Sends frames to "ChapelCast Camera" (our DirectShow filter, chapelcast_vcam.dll).
// On non-Windows platforms this is a no-op stub so the rest of the app still builds and runs.

#include <QString>

#include <cstdint>

class VirtualCamera {
 public:
  VirtualCamera() = default;
  ~VirtualCamera();

  // Loads chapelcast_vcam.dll from the application folder and creates the camera.
  bool open(int width, int height);
  void close();
  bool isOpen() const { return camera_ != nullptr; }

  // Sends one top-down 24-bit BGR frame of the size given to open().
  void send(const uint8_t* bgr24);
  // True while an app such as Zoom is reading from the camera.
  bool isConnected() const;
  // True if the filter is registered with Windows (installer ran), so Zoom can see it.
  static bool isRegistered();

  QString status() const { return status_; }

 private:
  void* lib_ = nullptr;
  void* camera_ = nullptr;
  QString status_ = QStringLiteral("Not started");
};
