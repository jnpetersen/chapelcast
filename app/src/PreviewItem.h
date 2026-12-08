#pragma once
// Draws the latest program preview image in QML.

#include <QImage>
#include <QQuickPaintedItem>

class PreviewItem : public QQuickPaintedItem {
  Q_OBJECT
  QML_ELEMENT
 public:
  explicit PreviewItem(QQuickItem* parent = nullptr);
  void paint(QPainter* painter) override;

 public slots:
  void setImage(const QImage& image);

 private:
  QImage image_;
};
