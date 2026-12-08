#pragma once
// Building / ward settings. Until the server exists (milestone 3) they come from a local file:
//   Documents\ChapelCast\chapelcast-config.json
// with media in Documents\ChapelCast\Media. The shape mirrors what the server will send, so
// milestone 4 only swaps where it is read from.
//
// Everything except `wardChoice` will be owned by the STS (admin website). `wardChoice` is the
// ward's own pick of what its sacrament screen shows.

#include <QList>
#include <QString>
#include <QStringList>

struct PresetConfig {
  QString label;
  int number = 0;  // NDI preset number sent to the camera
};

struct LibraryImage {
  QString id;
  QString file;          // in the media folder
  bool hasText = false;  // false: ChapelCast adds the stake's lower-third text
};

struct LibraryVideo {
  QString id;
  QString title;
  QString file;      // in the media folder (shared outside the app in v1)
  qint64 size = 0;   // expected size in bytes; 0 = don't check
};

struct WardChoice {
  enum class Type { Images, Video };
  Type type = Type::Images;
  QStringList images;  // ordered image ids; empty = all library images
  QString video;       // video id
};

struct AppConfig {
  // Stake (STS)
  QString stakeName;
  QString sacramentText = QStringLiteral("Sacrament in Progress");
  QString standbyText = QStringLiteral("We’ll be right back");
  int slideSeconds = 20;
  double slideFadeSeconds = 2.0;
  int transitionMs = 750;
  // Building / ward (STS)
  QString wardName;
  QString buildingName;
  QString cameraNdiName;  // empty: use the camera last connected in the Status window
  QList<PresetConfig> presets;
  QList<LibraryImage> images;
  QList<LibraryVideo> videos;
  // Ward
  WardChoice wardChoice;

  static QString folder();       // Documents\ChapelCast
  static QString mediaFolder();  // Documents\ChapelCast\Media
  static QString filePath();     // Documents\ChapelCast\chapelcast-config.json

  // Loads the file; if it is missing, writes an example one first. `error` gets a readable reason
  // when the file exists but cannot be used (the defaults are returned then).
  static AppConfig load(QString* error = nullptr);
  bool save(QString* error = nullptr) const;

  const LibraryImage* image(const QString& id) const;
  const LibraryVideo* video(const QString& id) const;
};
