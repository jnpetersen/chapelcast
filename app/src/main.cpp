#include "AppController.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>

#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#endif

namespace {
QFile* g_logFile = nullptr;
QMutex g_logMutex;

// Writes every log line to %LOCALAPPDATA%\ChapelCast\logs\chapelcast-YYYYMMDD.log as well as the console,
// so testers can send us the log after a Sunday.
void logHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
  static const char* names[] = {"DEBUG", "WARN ", "CRIT ", "FATAL", "INFO "};
  const QString line = QStringLiteral("%1 %2 [%3] %4\n")
                           .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
                                QString::fromLatin1(names[type]),
                                QString::fromLatin1(ctx.category ? ctx.category : "default"), msg);
  QMutexLocker lock(&g_logMutex);
  if (g_logFile) {
    g_logFile->write(line.toUtf8());
    g_logFile->flush();
  }
  fputs(line.toLocal8Bit().constData(), stderr);
}

void setUpLogging() {
  const QString dir =
      QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("logs"));
  QDir().mkpath(dir);
  g_logFile = new QFile(QDir(dir).filePath(
      QStringLiteral("chapelcast-%1.log").arg(QDate::currentDate().toString(QStringLiteral("yyyyMMdd")))));
  if (!g_logFile->open(QIODevice::Append | QIODevice::Text)) {
    delete g_logFile;
    g_logFile = nullptr;
  }
  qInstallMessageHandler(logHandler);
}
}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
  timeBeginPeriod(1);  // 1 ms timer resolution so the 30 fps output clock is steady
#endif
  QGuiApplication app(argc, argv);
  QCoreApplication::setOrganizationName(QStringLiteral("ChapelCast"));
  QCoreApplication::setApplicationName(QStringLiteral("ChapelCast"));
  QCoreApplication::setApplicationVersion(QStringLiteral(CHAPELCAST_VERSION));
  QQuickStyle::setStyle(QStringLiteral("Basic"));
  setUpLogging();

  AppController controller;
  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                   Qt::QueuedConnection);
  engine.load(QUrl(QStringLiteral("qrc:/qt/qml/ChapelCast/qml/Main.qml")));
  controller.start();

  const int rc = app.exec();
#ifdef _WIN32
  timeEndPeriod(1);
#endif
  return rc;
}
