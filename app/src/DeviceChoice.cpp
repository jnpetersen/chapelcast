#include "DeviceChoice.h"

#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <tuple>

namespace DeviceChoice {

bool isOurOwn(const QString& name) {
  return name.contains(QStringLiteral("ChapelCast"), Qt::CaseInsensitive) ||
         name.contains(QStringLiteral("CABLE Output"), Qt::CaseInsensitive);
}

int find(const QList<LocalDevice>& devices, const QString& id, const QString& name) {
  int byName = -1, matches = 0;
  for (int i = 0; i < devices.size(); ++i) {
    if (!id.isEmpty() && devices[i].id == id) return i;
    if (!name.isEmpty() && devices[i].name == name) {
      byName = i;
      ++matches;
    }
  }
  return matches == 1 ? byName : -1;
}

namespace {
// The words that identify a product: "Microphone (Logitech BRIO)" -> logitech, brio.
QSet<QString> productWords(const QString& name) {
  static const QRegularExpression split(QStringLiteral("[^\\p{L}\\p{N}]+"));
  static const QSet<QString> generic{"camera", "webcam", "cam", "microphone", "mic", "video", "audio", "usb", "usb2", "usb3",
                                     "hd", "fhd", "uhd", "4k", "1080p", "720p", "digital", "interface", "device", "integrated",
                                     "built", "in", "front", "rear", "array", "line", "input", "the", "capture", "analog",
                                     "0", "1", "2", "3", "4", "10", "high", "definition", "source", "facing"};
  QSet<QString> words;
  for (const QString& w : name.toLower().split(split, Qt::SkipEmptyParts))
    if (!generic.contains(w)) words.insert(w);
  return words;
}
}  // namespace

int soundFor(const QString& camera, const QList<LocalDevice>& microphones) {
  // The whole camera name inside the microphone's: how most capture cards appear.
  QList<int> hits;
  static const QStringList vague{"camera", "webcam", "usb camera", "integrated camera", "integrated webcam", "hd webcam"};
  if (!vague.contains(camera.trimmed().toLower()))
    for (int i = 0; i < microphones.size(); ++i)
      if (microphones[i].name.contains(camera.trimmed(), Qt::CaseInsensitive)) hits << i;
  if (hits.size() == 1) return hits[0];

  // Otherwise every product word of the microphone must be in the camera's name.
  hits.clear();
  const QSet<QString> cam = productWords(camera);
  for (int i = 0; i < microphones.size(); ++i) {
    const QSet<QString> mic = productWords(microphones[i].name);
    if (!mic.isEmpty() && cam.contains(mic)) hits << i;
  }
  return hits.size() == 1 ? hits[0] : -1;
}

int bestMode(const QList<CameraMode>& modes) {
  int best = -1;
  std::tuple<bool, double, double, double, bool> bestScore;
  for (int i = 0; i < modes.size(); ++i) {
    const CameraMode& m = modes[i];
    if (m.width <= 0 || m.height <= 0) continue;
    const std::tuple<bool, double, double, double, bool> score{
        m.maxFps >= 24,                                                  // fluid first,
        std::min({m.width / 1920.0, m.height / 1080.0, 1.0}),            // then as sharp as our output,
        -static_cast<double>(m.width) * m.height,                        // but no more pixels than useful,
        -std::abs(m.maxFps - 30.0),                                      // at about 30 pictures a second,
        !m.compressed};                                                  // and uncompressed if there's a choice.
    if (best < 0 || score > bestScore) {
      best = i;
      bestScore = score;
    }
  }
  return best;
}

}  // namespace DeviceChoice
