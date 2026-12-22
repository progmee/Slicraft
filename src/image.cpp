#include "image.h"

#include <QGraphicsDropShadowEffect>
#include <QPainter>

#include <algorithm>

void ImageView::renderImage(const QImage& image) {
    if (image.isNull())
        return;

    // Re-rendering the same picture (a second Apply, a display-mode toggle)
    // should leave the viewport where the user put it; only a genuinely new
    // image earns a refit.
    const bool sameSize = item != nullptr && item->pixmap().size() == image.size();
    const QTransform previous = transform();

    scene->clear();
    item = nullptr;

    QPixmap pixmap = QPixmap::fromImage(image);
    item = scene->addPixmap(pixmap);
    item->setTransformationMode(Qt::SmoothTransformation);

    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect();
    shadow->setBlurRadius(28);
    shadow->setOffset(0, 2);
    shadow->setColor(QColor(0, 0, 0, 110));
    item->setGraphicsEffect(shadow);

    scene->setSceneRect(item->boundingRect());

    if (sameSize) {
        setTransform(previous);
    }
    else {
        resetTransform();
        fitInView(item, Qt::KeepAspectRatio);
        zoom = transform().m11();
    }
}

void ImageView::setCanvasColours(const QColor& __base, const QColor& __alt) {
    canvasBase = __base;
    canvasAlt = __alt;

    viewport()->update();
}

ImageView::ImageView(QWidget* parent) : QGraphicsView(parent) {
    scene = new QGraphicsScene(this);
    setScene(scene); // Initialize scene

    setFrameShape(QFrame::NoFrame);
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    // Zoom follows the cursor instead of the viewport centre.
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);

    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
};

void ImageView::drawBackground(QPainter *painter, const QRectF &rect) {
    Q_UNUSED(rect);

    // Painted in viewport coordinates so the squares keep their size as the
    // scene is zoomed; QSS cannot express a chequerboard at all.
    painter->save();
    painter->resetTransform();

    const QRect viewportRect = viewport()->rect();

    painter->fillRect(viewportRect, canvasBase);

    // The chequerboard reads as "this area is transparent", which is a lie
    // when nothing has been loaded yet -- an empty view stays flat.
    if (item == nullptr) {
        painter->restore();
        return;
    }

    painter->setPen(Qt::NoPen);
    painter->setBrush(canvasAlt);

    const int cell = 16;

    for (int y = 0; y < viewportRect.height(); y += cell) {
        const int offset = ((y / cell) % 2) * cell;

        for (int x = offset; x < viewportRect.width(); x += cell * 2) {
            painter->drawRect(x, y, cell, cell);
        }
    }

    painter->restore();
}

void ImageView::wheelEvent(QWheelEvent *event) {
    const QPoint delta = event->angleDelta();

    if (delta.y() == 0) {
        return;
    }

    const double target = std::clamp(
        delta.y() > 0 ? zoom * stepZoom : zoom / stepZoom,
        minZoom,
        maxZoom
        );

    // AnchorUnderMouse only honours relative scaling, so apply the ratio
    // between where we are and where we want to be.
    const double factor = target / zoom;

    scale(factor, factor);
    zoom = target;

    event->accept();
}

void ImageView::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton) {
        drag = true; // Change drag flag value
        lastMousePos = event->pos();

        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();

        return;
    }

    QGraphicsView::mousePressEvent(event);
}

void ImageView::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton) {
        drag = false; // Change drag flag value

        viewport()->unsetCursor();
        event->accept();

        return;
    }

    QGraphicsView::mouseReleaseEvent(event);
}

void ImageView::mouseMoveEvent(QMouseEvent *event) {
    // While image drag
    if (drag) {
        QPoint mousePos = event->pos();

        QPoint delta = mousePos - lastMousePos;

        // Chagne horizontal and vertical positions
        horizontalScrollBar()->setValue( horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue( verticalScrollBar()->value() - delta.y() );

        lastMousePos = mousePos;

        return;
    }

    QGraphicsView::mouseMoveEvent(event);
}
