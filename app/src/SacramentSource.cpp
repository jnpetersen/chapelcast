#include "SacramentSource.h"

#include <chapelcast/Slideshow.h>
#include <chapelcast/VideoConvert.h>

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
  QStringList warnings;       // shown to volunteers
  QStringList imageWarnings;  // only matter when the pictures are what's shown
  const QDir media(AppConfig::mediaFolder());

  // Images: the ward's ordered choice, or all of the stake's images if it chose none.
  QStringList ids = config.wardChoice.images;
  if (ids.isEmpty())
    for (const auto& i : config.images) ids << i.id;
  auto slides = std::make_shared<Slides>();
  slides->holdMs = config.slideSeconds * 1000;
  slides->fadeMs = static_cast<int>(config.slideFadeSeconds * 1000);
  for (const QString& id : ids) {
    const LibraryImage* li = config.image(id);
    if (!li) continue;
    const QString path = media.filePath(li->file);
    QImageReader reader(path);
    reader.setAutoTransform(true);  // respect phone-photo rotation
    const QImage img = reader.read();
    if (img.isNull()) {
      imageWarnings << QStringLiteral("Image %1 is missing from the Media folder").arg(li->file);
      continue;
    }
    slides->frames.push_back(renderSlide(img, li->hasText ? QString() : config.sacramentText));
  }

  // Video: only if the ward chose one, the file is present, and it is the one the STS assigned.
  bool useVideo = false;
  QString videoName;
  if (config.wardChoice.type == WardChoice::Type::Video) {
    const LibraryVideo* lv = config.video(config.wardChoice.video);
    if (!lv) {
      warnings << QStringLiteral("The chosen video is not in the stake's library");
    } else {
      const QFileInfo fi(media.filePath(lv->file));
      videoName = lv->file;
      if (!fi.exists()) {
        warnings << QStringLiteral("Video %1 is not in Documents\\ChapelCast\\Media").arg(lv->file);
      } else if (lv->size > 0 && fi.size() != lv->size) {
        warnings << QStringLiteral("%1 isn't the video your STS assigned").arg(lv->file);
        qCWarning(lcSacrament) << "video size" << fi.size() << "expected" << lv->size;
      } else {
        useVideo = true;
        if (media_->file() != fi.absoluteFilePath()) media_->setFile(fi.absoluteFilePath());
      }
    }
  }
  if (!useVideo) media_->setFile(QString());

  {
    std::lock_guard<std::mutex> lock(mutex_);
    slides_ = slides;
    plain_ = renderSlide(QImage(), config.sacramentText);
  }
  usingVideo_ = useVideo;

  if (useVideo) {
    summary_ = QStringLiteral("Video: %1").arg(videoName);
  } else if (!slides->frames.empty()) {
    summary_ = slides->frames.size() == 1 ? QStringLiteral("1 image")
                                          : QStringLiteral("%1 images").arg(slides->frames.size());
    if (config.wardChoice.type == WardChoice::Type::Video) summary_ += QStringLiteral(" (instead of the video)");
  } else {
    summary_ = QStringLiteral("Plain “%1” screen").arg(config.sacramentText);
  }
  if (!useVideo) warnings << imageWarnings;
  warning_ = warnings.join(QStringLiteral(" · "));
  qCInfo(lcSacrament) << "sacrament screen:" << summary_ << (warning_.isEmpty() ? QString() : "- " + warning_);
  emit changed();
}

void SacramentSource::start() {
  haveVideoFrame_ = false;
  if (usingVideo_) media_->restart();
}

void SacramentSource::stop() { media_->pause(); }

void SacramentSource::render(int64_t elapsedMs, std::vector<uint8_t>& out) {
  if (usingVideo_) {
    if (media_->latestFrame(videoFrame_)) {
      bgraToBgr24Fit(videoFrame_.data.data(), videoFrame_.width, videoFrame_.height, videoFrame_.stride,
                     videoBgr_.data(), kOutputWidth, kOutputHeight);
      haveVideoFrame_ = true;
    }
    if (haveVideoFrame_) {
      std::memcpy(out.data(), videoBgr_.data(), out.size());
      return;
    }
    // First moments while the video starts: fall through to the images / plain screen.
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
  const auto& a = slides->frames[pos.index];
  const auto& b = slides->frames[pos.next];
  blendBytes(a.data(), b.data(), out.data(), out.size(), pos.blend);
}
