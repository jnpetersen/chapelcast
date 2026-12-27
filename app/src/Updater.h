#pragma once
// Finds and installs new versions of ChapelCast from its GitHub releases.
//
// Nothing is ever installed without a click, and not while Zoom is using ChapelCast. The installer is
// checked against the SHA-256 GitHub publishes for it, then replaces and restarts the app.

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>

#include <memory>

class QNetworkReply;

struct Release {
  QString version;  // "0.5.0", empty if there is none
  QString url;
  QString sha256;
  QString notes;
  qint64 size = 0;
};

class Updater : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Provided by the application")
  // "idle" | "checking" | "current" | "available" | "downloading" | "installing" | "failed"
  Q_PROPERTY(QString state READ state NOTIFY changed)
  Q_PROPERTY(bool available READ available NOTIFY changed)  // a newer version is known
  Q_PROPERTY(QString version READ version NOTIFY changed)
  Q_PROPERTY(QString notes READ notes NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(double progress READ progress NOTIFY changed)
  Q_PROPERTY(bool blocked READ blocked NOTIFY changed)  // a meeting is running
  Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY changed)

 public:
  explicit Updater(QObject* parent = nullptr);
  ~Updater() override;

  // The newest release in GitHub's answer that is newer than `current` and has a usable installer.
  // The version comes from the installer's name, not the tag.
  static Release newest(const QByteArray& json, const QString& current);

  void start();  // begins looking by itself, if that's switched on
  void setBlocked(bool blocked);

  QString state() const { return state_; }
  bool available() const { return !release_.version.isEmpty(); }
  QString version() const { return release_.version; }
  QString notes() const { return release_.notes; }
  QString message() const { return message_; }
  double progress() const { return progress_; }
  bool blocked() const { return blocked_; }
  bool automatic() const { return automatic_; }
  void setAutomatic(bool on);

  Q_INVOKABLE void check();
  Q_INVOKABLE void update();
  Q_INVOKABLE void cancel();
  Q_INVOKABLE void openReleasePage();

  // Runs a downloaded installer; ChapelCast quits as soon as it has really started.
  void install(const QString& installer);

 signals:
  void changed();

 private:
  void set(const QString& state, const QString& message = {});
  void onChecked(QNetworkReply* reply);
  void onDownloaded();
  void waitForInstaller();
  static QString downloadFolder();

  QNetworkAccessManager net_;
  QNetworkReply* reply_ = nullptr;  // the download
  std::unique_ptr<QFile> file_;
  std::unique_ptr<QCryptographicHash> hash_;
  Release release_;
  QString state_ = QStringLiteral("idle");
  QString message_;
  double progress_ = 0;
  bool blocked_ = false;
  bool automatic_ = true;
  bool checking_ = false;
  QTimer checkTimer_;
  QTimer installTimer_;
  void* installer_ = nullptr;  // HANDLE
};
