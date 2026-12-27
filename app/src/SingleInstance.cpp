#include "SingleInstance.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QLocalSocket>
#include <QLoggingCategory>
#include <QThread>

#ifdef _WIN32
#include <windows.h>
#endif

Q_LOGGING_CATEGORY(lcInstance, "chapelcast.instance")

SingleInstance::SingleInstance(const QString& name, QObject* parent) : QObject(parent) {
  // Per Windows account: several people can be signed in at once.
  name_ = name + QLatin1Char('-') +
          QString::fromLatin1(QCryptographicHash::hash(QDir::homePath().toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
  server_.setSocketOptions(QLocalServer::UserAccessOption);
  connect(&server_, &QLocalServer::newConnection, this, &SingleInstance::answer);
}

bool SingleInstance::claim(int patienceMs) {
  QElapsedTimer waited;
  waited.start();
  do {
    QLocalSocket other;
    other.connectToServer(name_);
    if (!other.waitForConnected(500)) {
      QLocalServer::removeServer(name_);  // left behind by a crash (not on Windows)
      if (server_.listen(name_)) return true;
    } else {
#ifdef _WIN32
      AllowSetForegroundWindow(ASFW_ANY);  // Windows lets only the program just started bring a window forward
#endif
      if (other.waitForReadyRead(2000) && other.readAll().startsWith("shown")) return false;
    }
    QThread::msleep(200);
  } while (waited.elapsed() < patienceMs);
  // Better to open than to leave someone without ChapelCast on a Sunday.
  qCWarning(lcInstance) << "another ChapelCast is there but doesn't answer; opening anyway";
  return true;
}

void SingleInstance::answer() {
  while (QLocalSocket* s = server_.nextPendingConnection()) {
    qCInfo(lcInstance) << "ChapelCast was opened again: showing this one";
    emit showRequested();
    connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
    s->write("shown");
    s->flush();
  }
}
