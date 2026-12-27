#include "Config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

Q_LOGGING_CATEGORY(lcConfig, "chapelcast.config")

namespace {

QJsonObject toJson(const AppConfig& c) {
  QJsonArray presets;
  for (const auto& p : c.presets) presets.append(QJsonObject{{"label", p.label}, {"number", p.number}});
  QJsonArray library;
  for (const auto& m : c.library) {
    QJsonObject o{{"id", m.id}, {"type", m.video ? "video" : "picture"}, {"title", m.title}, {"file", m.file}};
    if (!m.video) o.insert("hasText", m.hasText);
    if (!m.design.isEmpty()) o.insert("design", m.design);
    library.append(o);
  }
  return QJsonObject{
      {"version", 2},
      {"ward", QJsonObject{{"name", c.wardName}, {"building", c.buildingName}}},
      {"screen",
       QJsonObject{{"sacramentText", c.sacramentText},
                   {"standbyText", c.standbyText},
                   {"slideSeconds", c.slideSeconds},
                   {"slideFadeSeconds", c.slideFadeSeconds},
                   {"transitionMs", c.transitionMs}}},
      {"camera", 
       QJsonObject{{"type", c.localCamera ? "local" : "ndi"},
                   {"ndiName", c.cameraNdiName},
                   {"localId", c.localCameraId},
                   {"localName", c.localCameraName},
                   {"soundId", c.soundId},
                   {"soundName", c.soundName},
                   {"presets", presets}}},
      {"library", library},
      {"chosen", QJsonArray::fromStringList(c.chosen)},
  };
}

// Version 0.2 files: a "stake" section, separate picture/video lists, and a "wardChoice".
void readVersion1Library(const QJsonObject& o, AppConfig& c) {
  const QJsonObject lib = o.value("library").toObject();
  QStringList pictures;
  for (const QJsonValue& v : lib.value("images").toArray()) {
    const QJsonObject i = v.toObject();
    MediaItem m;
    m.id = i.value("id").toString();
    m.file = i.value("file").toString();
    m.title = QFileInfo(m.file).completeBaseName();
    m.hasText = i.value("hasText").toBool();
    pictures << m.id;
    c.library.append(m);
  }
  for (const QJsonValue& v : lib.value("videos").toArray()) {
    const QJsonObject i = v.toObject();
    MediaItem m;
    m.id = i.value("id").toString();
    m.file = i.value("file").toString();
    m.title = i.value("title").toString();
    if (m.title.isEmpty()) m.title = QFileInfo(m.file).completeBaseName();
    m.video = true;
    c.library.append(m);
  }
  const QJsonObject choice = o.value("wardChoice").toObject();
  if (choice.value("type").toString() == QLatin1String("video")) {
    c.chosen = {choice.value("video").toString()};
  } else {
    for (const QJsonValue& v : choice.value("images").toArray()) c.chosen << v.toString();
    if (c.chosen.isEmpty()) c.chosen = pictures;  // empty used to mean "all"
  }
}

AppConfig fromJson(const QJsonObject& o) {
  AppConfig c;
  const QJsonObject screen = (o.contains("screen") ? o.value("screen") : o.value("stake")).toObject();
  c.sacramentText = screen.value("sacramentText").toString(c.sacramentText);
  c.standbyText = screen.value("standbyText").toString(c.standbyText);
  c.slideSeconds = qBound(3, screen.value("slideSeconds").toInt(c.slideSeconds), 600);
  c.slideFadeSeconds = qBound(0.0, screen.value("slideFadeSeconds").toDouble(c.slideFadeSeconds), 10.0);
  c.transitionMs = qBound(0, screen.value("transitionMs").toInt(c.transitionMs), 3000);

  const QJsonObject ward = o.value("ward").toObject();
  c.wardName = ward.value("name").toString();
  c.buildingName = ward.value("building").toString();

  const QJsonObject camera = o.value("camera").toObject();
  c.cameraNdiName = camera.value("ndiName").toString();
  c.localCameraId = camera.value("localId").toString();
  c.localCameraName = camera.value("localName").toString();
  c.localCamera = camera.value("type").toString() == QLatin1String("local") &&
                  !(c.localCameraId.isEmpty() && c.localCameraName.isEmpty());
  c.soundId = camera.value("soundId").toString();
  c.soundName = camera.value("soundName").toString();
  for (const QJsonValue& v : camera.value("presets").toArray()) {
    const QJsonObject p = v.toObject();
    if (c.presets.size() >= AppConfig::kMaxPresets) break;
    c.presets.append({p.value("label").toString(), qBound(0, p.value("number").toInt(), 99)});
  }

  if (o.value("library").isObject()) {
    readVersion1Library(o, c);
  } else {
    for (const QJsonValue& v : o.value("library").toArray()) {
      const QJsonObject i = v.toObject();
      MediaItem m;
      m.id = i.value("id").toString();
      m.file = i.value("file").toString();
      m.title = i.value("title").toString();
      m.video = i.value("type").toString() == QLatin1String("video");
      m.hasText = i.value("hasText").toBool();
      m.design = i.value("design").toString();
      c.library.append(m);
    }
    for (const QJsonValue& v : o.value("chosen").toArray()) c.chosen << v.toString();
  }
  // Files must stay inside the media folder.
  c.library.removeIf([](const MediaItem& m) {
    return m.id.isEmpty() || m.file.isEmpty() || QFileInfo(m.file).fileName() != m.file ||
           (!m.design.isEmpty() && QFileInfo(m.design).fileName() != m.design);
  });
  return c;
}

}  // namespace

QString AppConfig::folder() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(QStringLiteral("ChapelCast"));
}
QString AppConfig::mediaFolder() { return QDir(folder()).filePath(QStringLiteral("Media")); }
QString AppConfig::designsFolder() { return QDir(mediaFolder()).filePath(QStringLiteral("Designs")); }
QString AppConfig::filePath() { return QDir(folder()).filePath(QStringLiteral("chapelcast-config.json")); }
QString AppConfig::newId() { return QUuid::createUuid().toString(QUuid::Id128).left(12); }

bool AppConfig::isPictureFile(const QString& name) {
  static const QSet<QString> ext = {"jpg", "jpeg", "png", "bmp", "gif", "webp"};
  return ext.contains(QFileInfo(name).suffix().toLower());
}
bool AppConfig::isVideoFile(const QString& name) {
  static const QSet<QString> ext = {"mp4", "m4v", "mov", "mkv", "wmv", "avi", "webm"};
  return ext.contains(QFileInfo(name).suffix().toLower());
}

AppConfig AppConfig::defaults() {
  AppConfig c;
  const QStringList labels = {QStringLiteral("Pulpit"), QStringLiteral("Wide"),  QStringLiteral("Stand"),
                              QStringLiteral("Choir"),  QStringLiteral("Table"), QStringLiteral("Organ"),
                              QStringLiteral("Left"),   QStringLiteral("Right"), QStringLiteral("Congregation")};
  for (int i = 0; i < labels.size(); ++i) c.presets.append({labels[i], i + 1});
  return c;
}

AppConfig AppConfig::parse(const QByteArray& json, QString* error) {
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
  if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
    if (error)
      *error = QStringLiteral("Settings file has a mistake near character %1: %2").arg(pe.offset).arg(pe.errorString());
    qCWarning(lcConfig) << "settings file error:" << pe.errorString() << "at" << pe.offset;
    return defaults();
  }
  return fromJson(doc.object());
}

QByteArray AppConfig::toBytes() const { return QJsonDocument(toJson(*this)).toJson(QJsonDocument::Indented); }

AppConfig AppConfig::load(QString* error) {
  QDir().mkpath(mediaFolder());
  QFile f(filePath());
  if (!f.exists()) {
    const AppConfig c = defaults();
    c.save();
    qCInfo(lcConfig) << "wrote new settings to" << filePath();
    return c;
  }
  if (!f.open(QIODevice::ReadOnly)) {
    if (error) *error = QStringLiteral("Can't read %1").arg(filePath());
    return defaults();
  }
  const AppConfig c = parse(f.readAll(), error);
  qCInfo(lcConfig) << "loaded settings:" << c.library.size() << "pictures/videos," << c.chosen.size() << "chosen,"
                   << c.presets.size() << "presets";
  return c;
}

bool AppConfig::save(QString* error) const {
  QDir().mkpath(folder());
  QSaveFile f(filePath());
  if (!f.open(QIODevice::WriteOnly)) {
    if (error) *error = f.errorString();
    return false;
  }
  f.write(toBytes());
  if (!f.commit()) {
    if (error) *error = f.errorString();
    return false;
  }
  return true;
}

bool AppConfig::syncWithFolder(const QString& folder) {
  bool changed = false;
  const QDir dir(folder);
  QSet<QString> known;
  for (qsizetype i = library.size() - 1; i >= 0; --i) {
    const MediaItem& m = library[i];
    // The 0.2 example entries never had files: drop them even though they count as chosen.
    const bool placeholder = (m.id == QLatin1String("img1") && m.file == QLatin1String("sacrament1.jpg")) ||
                             (m.id == QLatin1String("vid1") && m.file == QLatin1String("sacrament.mp4"));
    if (!dir.exists(m.file) && (placeholder || !chosen.contains(m.id))) {
      chosen.removeAll(m.id);
      library.removeAt(i);
      changed = true;
    } else {
      known.insert(m.file.toLower());
    }
  }
  const QFileInfoList files = dir.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase);
  for (const QFileInfo& fi : files) {
    const QString name = fi.fileName();
    const bool video = isVideoFile(name);
    if ((!video && !isPictureFile(name)) || known.contains(name.toLower())) continue;
    MediaItem m;
    m.id = newId();
    m.file = name;
    m.title = fi.completeBaseName();
    m.video = video;
    library.append(m);
    changed = true;
  }
  return changed;
}

const MediaItem* AppConfig::item(const QString& id) const {
  for (const auto& m : library)
    if (m.id == id) return &m;
  return nullptr;
}
MediaItem* AppConfig::item(const QString& id) {
  for (auto& m : library)
    if (m.id == id) return &m;
  return nullptr;
}

QStringList AppConfig::validChoice(const QStringList& ids) const {
  QStringList out;
  for (const QString& id : ids) {
    const MediaItem* m = item(id);
    if (!m || out.contains(id)) continue;
    if (m->video) return {id};
    out << id;
  }
  return out;
}
