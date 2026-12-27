#include "MediaImport.h"

#include "Config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

QString MediaImport::freeName(const QString& folder, const QString& wanted) {
  const QDir dir(folder);
  if (!dir.exists(wanted)) return wanted;
  const QFileInfo fi(wanted);
  const QString suffix = fi.suffix().isEmpty() ? QString() : QLatin1Char('.') + fi.suffix();
  for (int n = 2;; ++n) {
    const QString name = QStringLiteral("%1 (%2)%3").arg(fi.completeBaseName()).arg(n).arg(suffix);
    if (!dir.exists(name)) return name;
  }
}

MediaImport::Result MediaImport::copyInto(const QString& folder, const QStringList& paths) {
  Result r;
  QDir().mkpath(folder);
  const QDir dir(folder);
  for (const QString& path : paths) {
    const QFileInfo fi(path);
    const QString name = fi.fileName();
    if (!fi.isFile()) {
      r.problems << QStringLiteral("%1 can\u2019t be found.").arg(name.isEmpty() ? path : name);
      continue;
    }
    const QString suffix = fi.suffix().toLower();
    if (suffix == QLatin1String("heic") || suffix == QLatin1String("heif")) {
      r.problems << QStringLiteral("%1 is an iPhone HEIC photo, which can\u2019t be used directly. Open it in Photos, save it as JPG, and add that.").arg(name);
      continue;
    }
    if (!AppConfig::isVideoFile(name)) {
      if (!AppConfig::isPictureFile(name)) {
        r.problems << QStringLiteral("%1 isn\u2019t a picture or video ChapelCast can use.").arg(name);
        continue;
      }
      QImageReader reader(path);
      reader.setDecideFormatFromContent(true);
      if (!reader.canRead()) {
        r.problems << QStringLiteral("%1 can\u2019t be opened as a picture.").arg(name);
        continue;
      }
    }
    if (QFileInfo(fi.absolutePath()) == QFileInfo(dir.absolutePath())) {
      r.files << name;
      continue;
    }
    const QString target = freeName(folder, name);
    const QString part = dir.filePath(target + QStringLiteral(".part"));
    QFile::remove(part);
    QFile in(path);
    if (!in.copy(part) || !QFile::rename(part, dir.filePath(target))) {
      QFile::remove(part);
      r.problems << QStringLiteral("%1 could not be copied (%2).").arg(name, in.errorString());
      continue;
    }
    // A copy of a read-only file (USB stick, CD) would otherwise be impossible to delete later.
    QFile::setPermissions(dir.filePath(target), QFile::permissions(dir.filePath(target)) | QFile::WriteOwner);
    r.files << target;
  }
  return r;
}
