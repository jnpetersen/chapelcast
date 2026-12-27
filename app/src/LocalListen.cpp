#include "LocalListen.h"

#include "AudioDevices.h"
#include "AudioOutput.h"

#include <QAudioSink>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcAudio)

LocalListen::LocalListen(std::shared_ptr<chapelcast::MonitorFeed> feed, QObject* parent)
    : QObject(parent), feed_(std::move(feed)) {}

LocalListen::~LocalListen() { close(); }

QList<LocalDevice> LocalListen::speakers() {
  QList<LocalDevice> list;
  for (const QAudioDevice& d : currentAudioOutputs())
    if (!isVbCable(d)) list << LocalDevice{QString::fromUtf8(d.id()), d.description()};
  return list;
}

void LocalListen::setDevice(const LocalDevice& device) {
  if (device == wanted_) return;
  wanted_ = device;
  if (on()) {
    close();
    open();
  }
  emit changed();
}

void LocalListen::setOn(bool on) {
  if (on == this->on()) return;
  problem_.clear();
  if (on)
    open();
  else
    close();
  qCInfo(lcAudio) << "listening on this computer:" << (this->on() ? "on" : "off") << problem_;
  emit changed();
}

void LocalListen::open() {
  const QList<QAudioDevice> devices = currentAudioOutputs();
  QList<LocalDevice> list;
  int index = -1;
  for (const QAudioDevice& d : devices) {
    if (wanted_ == LocalDevice{} && d.isDefault()) index = static_cast<int>(list.size());
    list << LocalDevice{QString::fromUtf8(d.id()), d.description()};
  }
  if (wanted_ != LocalDevice{}) index = DeviceChoice::find(list, wanted_.id, wanted_.name);
  if (index < 0) {
    problem_ = wanted_.name.isEmpty() ? QStringLiteral("This computer has no speakers or headphones.")
                                      : QStringLiteral("%1 isn\u2019t connected.").arg(wanted_.name);
    return;
  }
  const QAudioDevice dev = devices[index];
  if (isVbCable(dev)) {
    problem_ = QStringLiteral("Windows uses VB-CABLE as its speaker. Choose your real speakers or headphones in Settings.");
    return;
  }
  const QAudioFormat format = programFormat(dev);
  if (!format.isValid()) {
    problem_ = QStringLiteral("%1 can\u2019t play 48 kHz stereo. Choose another device in Settings.").arg(dev.description());
    return;
  }
  playing_ = list[index];
  feed_->reset();
  feed_->setOn(true);
  source_ = std::make_unique<ProgramAudioDevice>([feed = feed_](float* out, size_t frames) { feed->render(out, frames); },
                                                 format.sampleFormat());
  source_->open(QIODevice::ReadOnly);
  sink_ = new QAudioSink(dev, format, this);
  sink_->setBufferSize(format.bytesPerFrame() * chapelcast::kSampleRate / 20);
  // Queued: the sink must not be deleted from inside its own signal.
  connect(sink_, &QAudioSink::stateChanged, this, [this, sink = sink_](QAudio::State state) {
    if (sink == sink_ && state == QAudio::StoppedState) stopLost();
  }, Qt::QueuedConnection);
  sink_->start(source_.get());
  qCInfo(lcAudio) << "listening on" << dev.description();
}

void LocalListen::poll() {
  // Some systems quietly move a stream to another device instead of stopping it.
  if (on() && !speakers().contains(playing_)) stopLost();
}

void LocalListen::stopLost() {
  close();
  problem_ = QStringLiteral("Listening stopped: %1 was disconnected.").arg(playing_.name);
  qCWarning(lcAudio) << problem_;
  emit changed();
}

void LocalListen::close() {
  feed_->setOn(false);
  if (sink_) {
    QAudioSink* sink = sink_;
    sink_ = nullptr;
    sink->disconnect(this);
    sink->stop();
    delete sink;
  }
  source_.reset();
}
