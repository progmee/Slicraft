#ifndef IMAGE_H
#define IMAGE_H

#include <QColor>
#include <QGraphicsPixmapItem>
#include <QGraphicsView>
#include <QScrollBar>
#include <QWheelEvent>
#include <QWidget>

class ImageView : public QGraphicsView {
private:
    // Multiplicative, so every notch changes the view by the same proportion
    // rather than by a fixed amount that feels coarse when zoomed out.
    const double stepZoom = 1.15;

    // Rangs for zoom
    const double minZoom = 0.05;
    const double maxZoom = 20.;

    double zoom = 1.;
    bool drag = false;

    // Save last mouse position
    QPoint lastMousePos;

    QGraphicsScene* scene;
    QGraphicsPixmapItem* item = nullptr;

    // Chequerboard tones, refreshed by Window whenever the theme changes.
    QColor canvasBase = QColor("#1E1F22");
    QColor canvasAlt = QColor("#232428");

protected:
    // Mouse events
    void wheelEvent(QWheelEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

    void drawBackground(QPainter *painter, const QRectF &rect) override;

public:
    ImageView(QWidget* parent = nullptr);

    void renderImage(const QImage& image);
    void setCanvasColours(const QColor& __base, const QColor& __alt);
};

#endif // IMAGE_H
