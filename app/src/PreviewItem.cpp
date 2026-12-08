#include "PreviewItem.h"

#include <QPainter>

PreviewItem::PreviewItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
  setOpaquePainting(true);
  setFillColor(Qt::black);
}

void PreviewItem::setImage(const QImage& image) {
  image_ = image;
  update();
}

void PreviewItem::paint(QPainter* painter) {
  if (image_.isNull()) return;
  painter->setRenderHint(QPainter::SmoothPixmapTransform);
  painter->drawImage(boundingRect(), image_);
}
