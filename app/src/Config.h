#pragma once
// All of ChapelCast's settings. The app is standalone: everything lives on this computer in
//   Documents\ChapelCast\chapelcast-config.json
// with pictures and videos in Documents\ChapelCast\Media.

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

struct PresetConfig {
  QString label;
  int number = 0;  // NDI preset number sent to the camera
};

// The preset buttons of one NDI camera, kept under its NDI name so each building has its own.
struct CameraSetup {
  QList<PresetConfig> presets = standardPresets();
  bool fromZero = false;  // the camera counts presets from 0
  bool canMove = false;   // it has said that it can be steered (remembered: it takes a moment to say so)
  bool always = false;    // show the buttons even if it never says so

  bool showPresets() const { return (canMove || always) && !presets.isEmpty(); }
  static QList<PresetConfig> standardPresets();
};

// A picture or video that can be shown as the sacrament screen.
struct MediaItem {
  QString id;
  QString title;
  QString file;          // in the media folder
  bool video = false;
  bool hasText = false;  // pictures: false = ChapelCast adds the band with `sacramentText`
  QString design;        // made in the screen builder: Media\Designs\<design>.json
};

struct AppConfig {
  static constexpr int kMaxPresets = 9;  // what the screen has room for

  QString wardName;
  QString buildingName;
  QString zoomLink;  // the ward's webinar; empty = not set. May contain the passcode: never log it.

  QString sacramentText = QStringLiteral("Sacrament in Progress");
  QString standbyText = QStringLiteral("We\u2019ll be right back");
  int slideSeconds = 20;
  double slideFadeSeconds = 2.0;
  int transitionMs = 750;

  bool localCamera = false;  // use the USB/built-in camera below instead of the NDI one
  QString cameraNdiName;     // empty: use the camera last connected
  QString localCameraId;
  QString localCameraName;
  QString soundId;           // local cameras: the microphone to use; kNoSound = chosen to be silent,
  QString soundName;         // empty = not chosen yet
  static constexpr const char* kNoSound = "none";
  QMap<QString, CameraSetup> cameraSetups;            // by NDI name
  std::optional<QList<PresetConfig>> sharedPresets;  // from versions before 0.4, until adoptPresets()

  CameraSetup cameraSetup(const QString& ndiName) const { return cameraSetups.value(ndiName); }
  // Gives the old one-list-for-all presets to the camera they were made for. True if anything changed.
  bool adoptPresets(const QString& ndiName, bool fromZero);

  QList<MediaItem> library;
  QStringList chosen;  // what the sacrament screen shows: one video, or pictures in order

  static QString folder();         // Documents\ChapelCast
  static QString mediaFolder();    // Documents\ChapelCast\Media
  static QString designsFolder();  // Documents\ChapelCast\Media\Designs
  static QString filePath();       // Documents\ChapelCast\chapelcast-config.json

  static AppConfig defaults();

  // Loads the file; if it is missing, writes the defaults first. `error` gets a readable reason
  // when the file exists but cannot be used (the defaults are returned then).
  static AppConfig load(QString* error = nullptr);
  bool save(QString* error = nullptr) const;

  static AppConfig parse(const QByteArray& json, QString* error = nullptr);
  QByteArray toBytes() const;

  // Adds pictures/videos found in `folder` that aren't in the library yet, and drops entries whose
  // file is gone unless they are in use (those are reported as missing). True if anything changed.
  bool syncWithFolder(const QString& folder);

  const MediaItem* item(const QString& id) const;
  MediaItem* item(const QString& id);

  // Keeps only ids that exist, and either one video or pictures.
  QStringList validChoice(const QStringList& ids) const;

  // Finds the Zoom link in what someone pasted (the link itself or a whole invitation); "" if there is none.
  static QString findZoomLink(const QString& text);

  static bool isPictureFile(const QString& name);
  static bool isVideoFile(const QString& name);
  static QString newId();
};
