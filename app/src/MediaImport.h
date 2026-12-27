#pragma once
// Copying the user's pictures and videos into Documents\ChapelCast\Media.

#include <QString>
#include <QStringList>

namespace MediaImport {

struct Result {
  QStringList files;     // file names now in the folder, in the order given
  QStringList problems;  // readable, one per file that was refused
};

// A name in `folder` that isn't taken yet: "photo.jpg", "photo (2).jpg", ...
QString freeName(const QString& folder, const QString& wanted);

// Copies each file (blocking; run on a worker thread for videos). Files that are already in the
// folder are used as they are. Half-finished copies never appear under their final name.
Result copyInto(const QString& folder, const QStringList& paths);

}  // namespace MediaImport
