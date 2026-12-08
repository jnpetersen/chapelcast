#include "Config.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(lcConfig, "chapelcast.config")

namespace {

AppConfig exampleConfig() {
  AppConfig c;
  c.stakeName = QStringLiteral("Example Stake");
  c.wardName = QStringLiteral("Example Ward");
  c.buildingName = QStringLiteral("Example Building");
  const QStringList labels = {QStringLiteral("Pulpit"), QStringLiteral("Wide"),  QStringLiteral("Stand"),
                              QStringLiteral("Choir"),  QStringLiteral("Table"), QStringLiteral("Organ"),
                              QStringLiteral("Left"),   QStringLiteral("Right"), QStringLiteral("Congregation")};
  for (int i = 0; i < labels.size(); ++i) c.presets.append({labels[i], i + 1});
  c.images.append({QStringLiteral("img1"), QStringLiteral("sacrament1.jpg"), false});
  c.videos.append({QStringLiteral("vid1"), QStringLiteral("Ward sacrament video"), QStringLiteral("sacrament.mp4"), 0});
  c.wardChoice.type = WardChoice::Type::Images;
  return c;
}

QJsonObject toJson(const AppConfig& c) {
  QJsonArray presets;
  for (const auto& p : c.presets) presets.append(QJsonObject{{"label", p.label}, {"number", p.number}});
  QJsonArray images;
  for (const auto& i : c.images) images.append(QJsonObject{{"id", i.id}, {"file", i.file}, {"hasText", i.hasText}});
  QJsonArray videos;
  for (const auto& v : c.videos)
    videos.append(QJsonObject{{"id", v.id}, {"title", v.title}, {"file", v.file}, {"size", static_cast<double>(v.size)}});
  QJsonObject choice;
  if (c.wardChoice.type == WardChoice::Type::Video) {
    choice = {{"type", "video"}, {"video", c.wardChoice.video}};
  } else {
    choice = {{"type", "images"}, {"images", QJsonArray::fromStringList(c.wardChoice.images)}};
  }
  return QJsonObject{
      {"_comment", "ChapelCast settings. Until the STS website exists, edit this file by hand. "
                   "Media files go in the Media folder next to it."},
      {"stake",
       QJsonObject{{"name", c.stakeName},
                   {"sacramentText", c.sacramentText},
                   {"standbyText", c.standbyText},
                   {"slideSeconds", c.slideSeconds},
                   {"slideFadeSeconds", c.slideFadeSeconds},
                   {"transitionMs", c.transitionMs}}},
      {"ward", QJsonObject{{"name", c.wardName}, {"building", c.buildingName}}},
      {"camera", QJsonObject{{"ndiName", c.cameraNdiName}, {"presets", presets}}},
      {"library", QJsonObject{{"images", images}, {"videos", videos}}},
      {"wardChoice", choice},
  };
}

AppConfig fromJson(const QJsonObject& o) {
  AppConfig c;
  const QJsonObject stake = o.value("stake").toObject();
  c.stakeName = stake.value("name").toString();
  c.sacramentText = stake.value("sacramentText").toString(c.sacramentText);
  c.standbyText = stake.value("standbyText").toString(c.standbyText);
  c.slideSeconds = qBound(3, stake.value("slideSeconds").toInt(c.slideSeconds), 600);
  c.slideFadeSeconds = qBound(0.0, stake.value("slideFadeSeconds").toDouble(c.slideFadeSeconds), 10.0);
  c.transitionMs = qBound(0, stake.value("transitionMs").toInt(c.transitionMs), 3000);

  const QJsonObject ward = o.value("ward").toObject();
  c.wardName = ward.value("name").toString();
  c.buildingName = ward.value("building").toString();

  const QJsonObject camera = o.value("camera").toObject();
  c.cameraNdiName = camera.value("ndiName").toString();
  for (const QJsonValue& v : camera.value("presets").toArray()) {
    const QJsonObject p = v.toObject();
    if (c.presets.size() >= 9) break;  // the screen has room for nine
    c.presets.append({p.value("label").toString(), qBound(0, p.value("number").toInt(), 99)});
  }

  const QJsonObject lib = o.value("library").toObject();
  for (const QJsonValue& v : lib.value("images").toArray()) {
    const QJsonObject i = v.toObject();
    c.images.append({i.value("id").toString(), i.value("file").toString(), i.value("hasText").toBool()});
  }
  for (const QJsonValue& v : lib.value("videos").toArray()) {
    const QJsonObject i = v.toObject();
    c.videos.append({i.value("id").toString(), i.value("title").toString(), i.value("file").toString(),
                     static_cast<qint64>(i.value("size").toDouble())});
  }

  const QJsonObject choice = o.value("wardChoice").toObject();
  if (choice.value("type").toString() == QLatin1String("video")) {
    c.wardChoice.type = WardChoice::Type::Video;
    c.wardChoice.video = choice.value("video").toString();
  } else {
    c.wardChoice.type = WardChoice::Type::Images;
    for (const QJsonValue& v : choice.value("images").toArray()) c.wardChoice.images << v.toString();
  }
  return c;
}

}  // namespace

QString AppConfig::folder() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(QStringLiteral("ChapelCast"));
}
QString AppConfig::mediaFolder() { return QDir(folder()).filePath(QStringLiteral("Media")); }
QString AppConfig::filePath() { return QDir(folder()).filePath(QStringLiteral("chapelcast-config.json")); }

AppConfig AppConfig::load(QString* error) {
  QDir().mkpath(mediaFolder());
  QFile f(filePath());
  if (!f.exists()) {
    AppConfig example = exampleConfig();
    example.save();
    qCInfo(lcConfig) << "wrote example settings to" << filePath();
    return example;
  }
  if (!f.open(QIODevice::ReadOnly)) {
    if (error) *error = QStringLiteral("Can't read %1").arg(filePath());
    return exampleConfig();
  }
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
  if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
    if (error)
      *error = QStringLiteral("Settings file has a mistake near character %1: %2").arg(pe.offset).arg(pe.errorString());
    qCWarning(lcConfig) << "settings file error:" << pe.errorString() << "at" << pe.offset;
    return exampleConfig();
  }
  AppConfig c = fromJson(doc.object());
  qCInfo(lcConfig) << "loaded settings:" << c.wardName << "/" << c.buildingName << "-" << c.images.size() << "images,"
                   << c.videos.size() << "videos, choice"
                   << (c.wardChoice.type == WardChoice::Type::Video ? "video" : "images");
  return c;
}

bool AppConfig::save(QString* error) const {
  QDir().mkpath(folder());
  QSaveFile f(filePath());
  if (!f.open(QIODevice::WriteOnly)) {
    if (error) *error = f.errorString();
    return false;
  }
  f.write(QJsonDocument(toJson(*this)).toJson(QJsonDocument::Indented));
  if (!f.commit()) {
    if (error) *error = f.errorString();
    return false;
  }
  return true;
}

const LibraryImage* AppConfig::image(const QString& id) const {
  for (const auto& i : images)
    if (i.id == id) return &i;
  return nullptr;
}

const LibraryVideo* AppConfig::video(const QString& id) const {
  for (const auto& v : videos)
    if (v.id == id) return &v;
  return nullptr;
}
