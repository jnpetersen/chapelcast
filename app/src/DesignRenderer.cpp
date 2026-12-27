#include "DesignRenderer.h"

#include <chapelcast/Blur.h>

#include <QCache>
#include <QDateTime>
#include <QFileInfo>
#include <QFont>
#include <QImageReader>
#include <QPainter>
#include <QPen>
#include <QQuickWindow>
#include <QTextLayout>
#include <QTextOption>

#include <algorithm>
#include <cmath>

namespace {

double num(const QVariantMap& m, const char* key, double fallback, double lo, double hi) {
  const QVariant v = m.value(QLatin1String(key));
  bool ok = false;
  const double d = v.toDouble(&ok);
  return std::clamp(ok && std::isfinite(d) ? d : fallback, lo, hi);
}
bool flag(const QVariantMap& m, const char* key, bool fallback) {
  const QVariant v = m.value(QLatin1String(key));
  return v.isValid() ? v.toBool() : fallback;
}
QColor color(const QVariantMap& m, const char* key, const QColor& fallback) {
  const QColor c(m.value(QLatin1String(key)).toString());
  return c.isValid() ? c : fallback;
}

// Background photos, decoded once and reduced to a sensible size. UI thread only.
QImage loadPhoto(const QString& path) {
  static QCache<QString, QImage> cache(4);
  const QString key = path + QLatin1Char('|') + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
  if (const QImage* hit = cache.object(key)) return *hit;
  QImageReader reader(path);
  reader.setAutoTransform(true);  // respect phone-photo rotation
  QImage img = reader.read();
  if (img.isNull()) return {};
  constexpr int kMaxSide = 3840;
  if (img.width() > kMaxSide || img.height() > kMaxSide)
    img = img.scaled(kMaxSide, kMaxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
  cache.insert(key, new QImage(img));
  return img;
}

void drawBackground(QPainter& p, const QVariantMap& d, const QSize& size) {
  p.fillRect(QRect(QPoint(0, 0), size), color(d, "bgColor", QColor(0x1E, 0x2A, 0x3A)));
  const QString file = d.value(QStringLiteral("background")).toString();
  const QImage photo = file.isEmpty() ? QImage() : loadPhoto(file);
  if (photo.isNull()) return;
  const double sx = double(size.width()) / photo.width();
  const double sy = double(size.height()) / photo.height();
  const double scale = (flag(d, "fill", true) ? std::max(sx, sy) : std::min(sx, sy)) * num(d, "zoom", 1, 1, 4);
  const double w = photo.width() * scale;
  const double h = photo.height() * scale;
  // panX/panY slide the photo only as far as there is something hidden, so no gap ever appears.
  const double x = (size.width() - w) * (w > size.width() ? num(d, "panX", 0.5, 0, 1) : 0.5);
  const double y = (size.height() - h) * (h > size.height() ? num(d, "panY", 0.5, 0, 1) : 0.5);
  p.drawImage(QRectF(x, y, w, h), photo);
  const double dim = num(d, "dim", 0, 0, 0.9);
  if (dim > 0) p.fillRect(QRect(QPoint(0, 0), size), QColor::fromRgbF(0, 0, 0, static_cast<float>(dim)));
}

void drawText(QTextLayout& layout, QPainter& p, const QPointF& at, const QColor& fill, double outline,
              const QColor& outlineColor) {
  const auto pass = [&](const QTextCharFormat& f) {
    QTextLayout::FormatRange r;
    r.start = 0;
    r.length = static_cast<int>(layout.text().size());
    r.format = f;
    layout.draw(&p, at, {r});
  };
  if (outline > 0) {
    QTextCharFormat f;
    f.setForeground(outlineColor);
    f.setTextOutline(QPen(outlineColor, outline * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    pass(f);
  }
  QTextCharFormat f;
  f.setForeground(fill);
  pass(f);
}

QRectF drawLayer(QPainter& p, const QVariantMap& l, const QSize& size) {
  const double k = size.height() / 1080.0;  // design pixels -> output pixels
  QFont font(l.value(QStringLiteral("font"), QStringLiteral("Segoe UI")).toString());
  font.setPixelSize(std::max(1, qRound(num(l, "size", 84, 8, 600) * k)));
  font.setBold(flag(l, "bold", true));
  font.setItalic(flag(l, "italic", false));
  font.setHintingPreference(QFont::PreferNoHinting);  // same line breaks at every size

  QString text = l.value(QStringLiteral("text")).toString();
  text.replace(QLatin1Char('\n'), QChar::LineSeparator);
  QTextLayout layout(text, font);
  QTextOption option;
  const QString align = l.value(QStringLiteral("align"), QStringLiteral("center")).toString();
  option.setAlignment(align == QLatin1String("left")    ? Qt::AlignLeft
                      : align == QLatin1String("right") ? Qt::AlignRight
                                                        : Qt::AlignHCenter);
  option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  layout.setTextOption(option);

  const double boxW = num(l, "width", 0.8, 0.05, 1) * size.width();
  double h = 0;
  QRectF used;
  layout.beginLayout();
  for (;;) {
    QTextLine line = layout.createLine();
    if (!line.isValid()) break;
    line.setLineWidth(boxW);
    line.setPosition(QPointF(0, h));
    h += line.height();
    used |= line.naturalTextRect();
  }
  layout.endLayout();

  const QPointF origin(num(l, "x", 0.5, 0, 1) * size.width() - boxW / 2, num(l, "y", 0.5, 0, 1) * size.height() - h / 2);
  const QRectF textRect = QRectF(used.x(), 0, used.width(), h).translated(origin);
  if (text.trimmed().isEmpty()) return textRect.adjusted(-20 * k, 0, 20 * k, 0);

  if (flag(l, "band", false)) {
    QColor c = color(l, "bandColor", Qt::black);
    c.setAlphaF(static_cast<float>(num(l, "bandOpacity", 0.6, 0, 1)));
    const double padX = 48 * k, padY = 26 * k;
    if (flag(l, "bandFull", true)) {
      p.fillRect(QRectF(0, textRect.top() - padY, size.width(), textRect.height() + 2 * padY), c);
    } else {
      p.setPen(Qt::NoPen);
      p.setBrush(c);
      p.drawRoundedRect(textRect.adjusted(-padX, -padY, padX, padY), 18 * k, 18 * k);
    }
  }

  const double outline = num(l, "outline", 0, 0, 30) * k;
  if (flag(l, "shadow", true)) {
    const double blur = num(l, "shadowBlur", 14, 0, 80) * k;
    const double dist = num(l, "shadowDistance", 6, 0, 80) * k;
    const int pad = static_cast<int>(std::ceil(blur * 2 + outline)) + 4;
    const QRect area = textRect.toAlignedRect().adjusted(-pad, -pad, pad, pad);
    // Never allocate more than the picture needs, even for text dragged half off screen.
    const QRect clipped = area.intersected(QRect(QPoint(0, 0), size).adjusted(-pad, -pad, pad, pad));
    if (!clipped.isEmpty()) {
      QImage mask(clipped.size(), QImage::Format_ARGB32_Premultiplied);
      mask.fill(Qt::transparent);
      {
        QPainter mp(&mask);
        mp.setRenderHint(QPainter::Antialiasing);
        mp.setRenderHint(QPainter::TextAntialiasing);
        drawText(layout, mp, origin - clipped.topLeft(), Qt::black, outline, Qt::black);
      }
      QImage alpha = mask.convertToFormat(QImage::Format_Alpha8);
      chapelcast::blurAlpha(alpha.bits(), alpha.width(), alpha.height(), static_cast<int>(alpha.bytesPerLine()),
                            qRound(blur));
      QImage shadow(clipped.size(), QImage::Format_ARGB32_Premultiplied);
      shadow.fill(color(l, "shadowColor", Qt::black));
      {
        QPainter sp(&shadow);
        sp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        sp.drawImage(0, 0, alpha);
      }
      p.setOpacity(num(l, "shadowOpacity", 0.8, 0, 1));
      p.drawImage(QPointF(clipped.topLeft()) + QPointF(dist * 0.7071, dist * 0.7071), shadow);
      p.setOpacity(1);
    }
  }
  drawText(layout, p, origin, color(l, "color", Qt::white), outline, color(l, "outlineColor", Qt::black));
  return textRect;
}

}  // namespace

QImage DesignRenderer::render(const QVariantMap& design, const QSize& size, QList<QRectF>* textRects) {
  if (textRects) textRects->clear();
  if (size.isEmpty()) return {};
  QImage img(size, QImage::Format_ARGB32_Premultiplied);
  QPainter p(&img);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::TextAntialiasing);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  drawBackground(p, design, size);
  const QVariantList layers = design.value(QStringLiteral("layers")).toList();
  for (const QVariant& l : layers) {
    const QRectF r = drawLayer(p, l.toMap(), size);
    if (textRects)
      textRects->append(QRectF(r.x() / size.width(), r.y() / size.height(), r.width() / size.width(), r.height() / size.height()));
  }
  return img;
}

QVariantMap DesignRenderer::defaultLayer(const QString& text) {
  return {{"text", text},           {"font", "Segoe UI"},   {"size", 110},          {"bold", true},
          {"italic", false},        {"color", "#ffffff"},   {"align", "center"},    {"x", 0.5},
          {"y", 0.5},               {"width", 0.85},        {"shadow", true},       {"shadowColor", "#000000"},
          {"shadowOpacity", 0.8},   {"shadowBlur", 14},     {"shadowDistance", 6},  {"outline", 0},
          {"outlineColor", "#000000"}, {"band", false},     {"bandColor", "#000000"}, {"bandOpacity", 0.6},
          {"bandFull", true}};
}

QVariantMap DesignRenderer::defaultDesign(const QString& text) {
  return {{"background", ""}, {"bgColor", "#1e2a3a"}, {"fill", true}, {"zoom", 1}, {"panX", 0.5},
          {"panY", 0.5},      {"dim", 0},             {"layers", QVariantList{defaultLayer(text)}}};
}

// ---- DesignCanvas -----------------------------------------------------------------------------

DesignCanvas::DesignCanvas(QQuickItem* parent) : QQuickPaintedItem(parent) {}

void DesignCanvas::setDesign(const QVariantMap& d) {
  if (d == design_) return;
  design_ = d;
  polish();
  emit designChanged();
}

void DesignCanvas::geometryChange(const QRectF& n, const QRectF& o) {
  QQuickPaintedItem::geometryChange(n, o);
  polish();
}

void DesignCanvas::updatePolish() {
  const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
  image_ = DesignRenderer::render(design_, QSize(qRound(width() * dpr), qRound(height() * dpr)), &rects_);
  update();
  emit layerRectsChanged();
}

void DesignCanvas::paint(QPainter* painter) {
  if (!image_.isNull()) painter->drawImage(boundingRect(), image_);
}

QVariantList DesignCanvas::layerRects() const {
  QVariantList list;
  for (const QRectF& r : rects_)
    list.append(QRectF(r.x() * width(), r.y() * height(), r.width() * width(), r.height() * height()));
  return list;
}

int DesignCanvas::layerAt(qreal x, qreal y) const {
  if (width() <= 0 || height() <= 0) return -1;
  const QPointF p(x / width(), y / height());
  for (qsizetype i = rects_.size() - 1; i >= 0; --i)
    if (rects_[i].adjusted(-0.01, -0.01, 0.01, 0.01).contains(p)) return static_cast<int>(i);
  return -1;
}
