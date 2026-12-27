#include "SacramentSource.h"

#include <chapelcast/Slideshow.h>
#include <chapelcast/VideoConvert.h>

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QImageReader>
#include <QLoggingCategory>
#include <QPainter>

#include <cstring>

Q_LOGGING_CATEGORY(lcSacrament, "chapelcast.sacrament")

using namespace chapelcast;

SacramentSource::SacramentSource(std::shared_ptr<AudioRing> audio, QObject* parent)
    : QObject(parent), media_(new MediaSource(std::move(audio), this)) {
  videoBgr_.assign(static_cast<size_t>(kOutputWidth) * kOutputHeight * 3, 0);
  plain_ = renderSlide(QImage(), QStringLiteral("Sacrament in Progress"));
  slides_ = std::make_shared<Slides>();
  connect(media_, &MediaSource::statusChanged, this, &SacramentSource::changed);
}

std::vector<uint8_t> SacramentSource::renderSlide(const QImage& image, const QString& lowerThird) {
  QImage canvas(kOutputWidth, kOutputHeight, QImage::Format_RGB888);
  canvas.fill(image.isNull() ? QColor(0x1E, 0x2A, 0x3A) : QColor(Qt::black));
  QPainter p(&canvas);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::TextAntialiasing);
  if (!image.isNull()) {
    const FitRect r = fitRect(image.width(), image.height(), kOutputWidth, kOutputHeight);
    p.drawImage(QRect(r.x, r.y, r.w, r.h), image);
  }
  if (!lowerThird.isEmpty()) {
    if (image.isNull()) {
      // Plain screen: the text centred, no band needed.
      QFont f(QStringLiteral("Segoe UI"));
      f.setPixelSize(84);
      f.setBold(true);
      p.setFont(f);
      p.setPen(Qt::white);
      p.drawText(canvas.rect().adjusted(120, 0, -120, 0), Qt::AlignCenter | Qt::TextWordWrap, lowerThird);
    } else {
      // Lower-third band: soft dark strip across the bottom third, white text centred in it.
      const QRect band(0, 790, kOutputWidth, 150);
      p.fillRect(band, QColor(0, 0, 0, 150));
      QFont f(QStringLiteral("Segoe UI"));
      f.setPixelSize(64);
      f.setWeight(QFont::DemiBold);
      p.setFont(f);
      p.setPen(Qt::white);
      p.drawText(band.adjusted(80, 0, -80, 0), Qt::AlignCenter, lowerThird);
    }
  }
  p.end();
  std::vector<uint8_t> out(static_cast<size_t>(kOutputWidth) * kOutputHeight * 3);
  for (int y = 0; y < kOutputHeight; ++y) {  // RGB888 -> BGR24
    const uchar* s = canvas.constScanLine(y);
    uint8_t* d = &out[static_cast<size_t>(y) * kOutputWidth * 3];
    for (int x = 0; x < kOutputWidth; ++x) {
      d[x * 3 + 0] = s[x * 3 + 2];
      d[x * 3 + 1] = s[x * 3 + 1];
      d[x * 3 + 2] = s[x * 3 + 0];
    }
  }
  return out;
}

void SacramentSource::apply(const AppConfig& config) {
  QStringList warnings;
  const QDir media(AppConfig::mediaFolder());
  auto slides = std::make_shared<Slides>();
  slides->holdMs = config.slideSeconds * 1000;
  slides->fadeMs = static_cast<int>(config.slideFadeSeconds * 1000);
  QHash<QString, Frame> kept;
  QString video;
  QString title;

  for (const QString& id : config.chosen) {
    const MediaItem* m = config.item(id);
    if (!m) continue;
    const QFileInfo fi(media.filePath(m->file));
    if (!fi.exists()) {
      warnings << QStringLiteral("\u201c%1\u201d is missing from the Media folder").arg(m->title);
      continue;
    }
    title = m->title;
    if (m->video) {
      video = fi.absoluteFilePath();
      break;
    }
    const QString band = m->hasText ? QString() : config.sacramentText;
    const QString key = QStringLiteral("%1|%2|%3|%4")
                            .arg(m->file).arg(fi.lastModified().toMSecsSinceEpoch()).arg(fi.size()).arg(band);
    Frame frame = rendered_.value(key);
    if (!frame) {
      QImageReader reader(fi.absoluteFilePath());
      reader.setAutoTransform(true);  // respect phone-photo rotation
      const QImage img = reader.read();
      if (img.isNull()) {
        warnings << QStringLiteral("\u201c%1\u201d can\u2019t be opened as a picture").arg(m->title);
        continue;
      }
      frame = std::make_shared<const std::vector<uint8_t>>(renderSlide(img, band));
    }
    kept.insert(key, frame);
    slides->frames.push_back(frame);
  }
  rendered_ = kept;

  const bool useVideo = !video.isEmpty();
  const int count = static_cast<int>(slides->frames.size());
  {
    std::lock_guard<std::mutex> lock(mutex_);
    slides_ = slides;
    plain_ = renderSlide(QImage(), config.sacramentText);
  }
  if (useVideo) {
    if (media_->file() != video) {
      media_->setFile(video);
      videoChanged_ = true;  // don't show the previous video's last picture
      if (onAir_)
        media_->restart();
      else
        media_->pause();  // loads the first picture, so pressing Sacrament shows it at once
    }
  } else if (!media_->file().isEmpty()) {
    media_->setFile(QString());
  }
  usingVideo_ = useVideo;

  if (useVideo) {
    summary_ = QStringLiteral("Video: %1").arg(title);
  } else if (count > 0) {
    summary_ = count == 1 ? title : QStringLiteral("%1 pictures").arg(count);
  } else {
    summary_ = QStringLiteral("Plain \u201c%1\u201d screen").arg(config.sacramentText);
  }
  warning_ = warnings.join(QStringLiteral(" \u00b7 "));
  qCInfo(lcSacrament) << "sacrament screen:" << summary_ << warning_;
  emit changed();
}

void SacramentSource::start() {
  onAir_ = true;
  if (usingVideo_) media_->restart();
}

void SacramentSource::stop() {
  onAir_ = false;
  if (usingVideo_) media_->rewind();
}

void SacramentSource::render(int64_t elapsedMs, std::vector<uint8_t>& out) {
  if (usingVideo_) {
    if (videoChanged_.exchange(false)) haveVideoFrame_ = false;
    if (media_->latestFrame(videoFrame_)) {
      bgraToBgr24Fit(videoFrame_.data.data(), videoFrame_.width, videoFrame_.height, videoFrame_.stride,
                     videoBgr_.data(), kOutputWidth, kOutputHeight);
      haveVideoFrame_ = true;
    }
    if (haveVideoFrame_) {
      std::memcpy(out.data(), videoBgr_.data(), out.size());
      return;
    }
    // First moments while the video starts: fall through to the plain screen.
  }

  std::shared_ptr<const Slides> slides;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    slides = slides_;
    if (slides->frames.empty()) {
      std::memcpy(out.data(), plain_.data(), out.size());
      return;
    }
  }
  const SlidePosition pos =
      slideAt(elapsedMs, static_cast<int>(slides->frames.size()), slides->holdMs, slides->fadeMs);
  const auto& a = *slides->frames[pos.index];
  const auto& b = *slides->frames[pos.next];
  blendBytes(a.data(), b.data(), out.data(), out.size(), pos.blend);
}
