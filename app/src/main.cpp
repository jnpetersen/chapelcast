#include "AppController.h"
#include "Prereqs.h"
#include "Updater.h"
#include "WinInstall.h"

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
#include <QTimer>
#include <QUrl>

#include <cstdlib>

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

// "ChapelCast --install ndi|vbcable|camera": installs one prerequisite without the window and
// reports through the exit code. Used by the automated Windows test.
int installOnly(QCoreApplication& app, const QString& id) {
  Prereqs setup;
  setup.setUnattended(true);
  int rc = 1;
  QObject::connect(&setup, &Prereqs::finished, &app, [&](const QString& done, bool ok) {
    qInfo().noquote() << "install" << done << (ok ? "succeeded" : "failed") << setup.state(done) << setup.message(done);
    rc = ok ? 0 : setup.state(done) == QLatin1String("restart") ? 3 : 1;
    app.quit();
  });
  QTimer::singleShot(0, &app, [&] {
    setup.recheck();
    if (setup.isOk(id)) {
      qInfo().noquote() << id << "is already installed";
      rc = 0;
      app.quit();
      return;
    }
    setup.install(id);
    if (!setup.busy() && setup.state(id) != QLatin1String("failed")) app.exit(2);  // unknown name
  });
  QTimer::singleShot(5 * 60 * 1000, &app, [&] {
    qCritical() << "timed out:" << setup.state(id) << setup.message(id);
    std::_Exit(4);
  });
  app.exec();
  return rc;
}

// "ChapelCast --apply-update <installer>": what the Update button does once the download is checked.
// Used by the automated Windows test.
int applyUpdate(QCoreApplication& app, const QString& installer) {
  Updater updater;
  QObject::connect(&updater, &Updater::changed, &app, [&] {
    if (updater.state() == QLatin1String("failed")) app.exit(1);
  });
  QTimer::singleShot(0, &app, [&] { updater.install(installer); });
  return app.exec();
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
  const QStringList args = app.arguments();
  if (args.size() == 3 && args[1] == QLatin1String("--install")) return installOnly(app, args[2]);

  WinInstall::createMutex(QStringLiteral("ChapelCastRunning"));  // the installer waits for us to close
  if (args.size() == 3 && args[1] == QLatin1String("--apply-update")) return applyUpdate(app, args[2]);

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
