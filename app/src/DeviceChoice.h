#pragma once
// The rules for local cameras and microphones, kept apart from the hardware so they can be tested.

#include <QList>
#include <QString>

struct LocalDevice {
  QString id;    // from Windows; can change when a device moves to another USB port
  QString name;
  bool operator==(const LocalDevice&) const = default;
};

struct CameraMode {
  int width = 0;
  int height = 0;
  float maxFps = 0;
  bool compressed = false;
};

namespace DeviceChoice {

// Our own outputs. Using them as an input would feed Zoom's picture or sound back into itself.
bool isOurOwn(const QString& name);

// Finds a saved device: by id, or by name if exactly one has it. -1 if it isn't there.
int find(const QList<LocalDevice>& devices, const QString& id, const QString& name);

// The microphone that belongs to a camera or capture card (they share a name), or -1. Never guesses:
// picking the laptop's own microphone unasked could broadcast a private conversation.
int soundFor(const QString& camera, const QList<LocalDevice>& microphones);

// The mode closest to 1920x1080 that is still fluid, or -1 if there are none.
int bestMode(const QList<CameraMode>& modes);

}  // namespace DeviceChoice
