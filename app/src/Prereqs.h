#pragma once
// The software ChapelCast needs but can't contain: the NDI Runtime (licensed by Vizrt) and VB-CABLE
// (a signed audio driver by VB-Audio). For each one the user can press "Install for me" (download
// from the maker's site, check it, run it) or open the maker's page. Also repairs the registration
// of our own ChapelCast Camera.

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <thread>

class QNetworkReply;

class Prereqs : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Provided by the application")
  // [{id, name, why, credit, ok, state, message, progress, canInstall}]
  // state: "ok" | "missing" | "downloading" | "installing" | "failed" | "restart"
  Q_PROPERTY(QVariantList items READ items NOTIFY changed)
  Q_PROPERTY(bool allOk READ allOk NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  // Windows made VB-CABLE the normal speaker, so Zoom's own sound would loop into the meeting.
  Q_PROPERTY(bool cableIsDefaultSpeaker READ cableIsDefaultSpeaker NOTIFY changed)

 public:
  explicit Prereqs(QObject* parent = nullptr);
  ~Prereqs() override;

  QVariantList items() const;
  bool allOk() const;
  bool busy() const { return busy_ != None; }
  // False while a USB or built-in camera is in use.
  void setNdiNeeded(bool needed);
  bool cableIsDefaultSpeaker() const { return cableIsDefault_; }
  bool isOk(const QString& id) const;
  QString message(const QString& id) const;
  QString state(const QString& id) const;

  Q_INVOKABLE void install(const QString& id);
  Q_INVOKABLE void installMissing();  // one after the other
  Q_INVOKABLE void cancelDownload();
  Q_INVOKABLE void openPage(const QString& id);
  Q_INVOKABLE void openSoundSettings();
  Q_INVOKABLE void recheck();

  // For automated tests: no installer windows.
  void setUnattended(bool on) { unattended_ = on; }

 signals:
  void changed();
  void installed(const QString& id);         // now working: the app should start using it
  void finished(const QString& id, bool ok);  // an install attempt ended

 private:
  enum Id { None = -1, Ndi, VbCable, Camera, Count };
  struct Item {
    bool ok = false;
    QString state = QStringLiteral("missing");
    QString message;
    double progress = 0;
  };

  static Id idFrom(const QString& s);
  static bool detect(Id id);
  bool needed(Id id) const { return id != Ndi || ndiNeeded_; }
  void set(Id id, const QString& state, const QString& message);
  void startDownload(Id id);
  void onDownloaded(Id id);
  void runInstaller(Id id, const QString& file);
  void runCameraRepair();
  void afterInstaller(Id id, bool ok, const QString& error);
  void waitForDevice(Id id, int triesLeft);
  void finish(Id id, bool ok);
  QString workFolder() const;

  Item items_[Count];
  Id busy_ = None;
  bool queueAll_ = false;
  bool unattended_ = false;
  bool cableIsDefault_ = false;
  bool ndiNeeded_ = true;
  QNetworkAccessManager net_;
  QPointer<QNetworkReply> reply_;
  std::unique_ptr<QFile> file_;
  std::unique_ptr<QCryptographicHash> hash_;
  std::thread worker_;
  QTimer recheckTimer_;
};
