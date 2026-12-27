#pragma once
// Draws a sacrament screen made in the screen builder: a photo or plain colour with text on top.
// The same code draws the editor and the final 1920x1080 picture, so what you see is what Zoom gets.
//
// A design is plain JSON-like data. Sizes are in pixels on the 1080-line picture; positions are 0..1.
//   background: "" (colour) or a picture file path, bgColor, fill (crop to fill / fit whole),
//               zoom 1..4, panX/panY 0..1, dim 0..0.9
//   layers: [{ text, font, size, bold, italic, color, align "left|center|right", x, y (centre), width,
//              shadow, shadowColor, shadowOpacity, shadowBlur, shadowDistance,
//              outline (width), outlineColor, band, bandColor, bandOpacity, bandFull }]

#include <QImage>
#include <QList>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QSize>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace DesignRenderer {
// `textRects` gets each layer's text rectangle in 0..1 coordinates.
QImage render(const QVariantMap& design, const QSize& size, QList<QRectF>* textRects = nullptr);
QVariantMap defaultLayer(const QString& text);
QVariantMap defaultDesign(const QString& text);
}  // namespace DesignRenderer

// Live view of a design in QML.
class DesignCanvas : public QQuickPaintedItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QVariantMap design READ design WRITE setDesign NOTIFY designChanged)
  Q_PROPERTY(QVariantList layerRects READ layerRects NOTIFY layerRectsChanged)  // rects in item coordinates
 public:
  explicit DesignCanvas(QQuickItem* parent = nullptr);
  void paint(QPainter* painter) override;

  QVariantMap design() const { return design_; }
  void setDesign(const QVariantMap& d);
  QVariantList layerRects() const;
  Q_INVOKABLE int layerAt(qreal x, qreal y) const;  // topmost layer under the point, or -1

 signals:
  void designChanged();
  void layerRectsChanged();

 protected:
  void updatePolish() override;
  void geometryChange(const QRectF& n, const QRectF& o) override;

 private:
  QVariantMap design_;
  QImage image_;
  QList<QRectF> rects_;
};
