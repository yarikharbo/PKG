#include "RasterCanvas.h"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace {

int activeWidth(const VirtualGrid* grid, const scenes::Scene* scene) {
    if (grid) return grid->width();
    if (scene) return scene->width;
    return 0;
}

int activeHeight(const VirtualGrid* grid, const scenes::Scene* scene) {
    if (grid) return grid->height();
    if (scene) return scene->height;
    return 0;
}

} // namespace

RasterCanvas::RasterCanvas(QWidget* parent) : QWidget(parent) {
    setAutoFillBackground(false);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    updateGeometryForZoom();
}

void RasterCanvas::setGrid(const VirtualGrid* grid) {
    grid_ = grid;
    scene_ = nullptr;
    updateGeometryForZoom();
    update();
}

void RasterCanvas::setScene(const scenes::Scene* scene) {
    scene_ = scene;
    grid_ = nullptr;
    updateGeometryForZoom();
    update();
}

void RasterCanvas::setCellSize(int cellSize) {
    cellSize = std::clamp(cellSize, 1, 48);
    if (cellSize_ == cellSize) return;
    cellSize_ = cellSize;
    updateGeometryForZoom();
    update();
}

void RasterCanvas::setShowPixelBorders(bool show) {
    showPixelBorders_ = show;
    update();
}

void RasterCanvas::setShowCoordinateGrid(bool show) {
    showCoordinateGrid_ = show;
    update();
}

void RasterCanvas::setShowAxes(bool show) {
    showAxes_ = show;
    update();
}

void RasterCanvas::setShowLabels(bool show) {
    showLabels_ = show;
    update();
}

void RasterCanvas::setMarkers(bool visible, const QPoint& a, const QPoint& b) {
    markersVisible_ = visible;
    markerA_ = a;
    markerB_ = b;
    update();
}

QSize RasterCanvas::totalSize() const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    if (w <= 0 || h <= 0) return QSize(320, 240);
    return QSize(w * cellSize_ + kMarginLeft + kMarginRight,
                 h * cellSize_ + kMarginTop + kMarginBottom);
}

void RasterCanvas::updateGeometryForZoom() {
    setFixedSize(totalSize());
    updateGeometry();
}

QPointF RasterCanvas::cellCenter(int x, int y) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    const int column = x + w / 2;
    const int row = h / 2 - y;
    return QPointF(gridLeft() + (column + 0.5) * cellSize_,
                   gridTop() + (row + 0.5) * cellSize_);
}

QRectF RasterCanvas::cellRect(int x, int y) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    const int column = x + w / 2;
    const int row = h / 2 - y;
    return QRectF(gridLeft() + column * cellSize_, gridTop() + row * cellSize_,
                  cellSize_, cellSize_);
}

bool RasterCanvas::worldAt(const QPointF& position, int& x, int& y) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    if (w <= 0 || h <= 0) return false;
    const int column = static_cast<int>(std::floor((position.x() - gridLeft()) / cellSize_));
    const int row = static_cast<int>(std::floor((position.y() - gridTop()) / cellSize_));
    if (column < 0 || column >= w || row < 0 || row >= h) return false;
    x = column - w / 2;
    y = h / 2 - row;
    return true;
}

int RasterCanvas::gridLeft() const { return kMarginLeft; }
int RasterCanvas::gridTop() const { return kMarginTop; }

int RasterCanvas::gridWidth() const {
    return activeWidth(grid_, scene_) * cellSize_;
}

int RasterCanvas::gridHeight() const {
    return activeHeight(grid_, scene_) * cellSize_;
}

int RasterCanvas::tickStep() const {
    static const int steps[] = {1, 2, 5, 10, 20, 50, 100, 200};
    for (int step : steps) {
        if (step * cellSize_ >= 30) return step;
    }
    return 500;
}

void RasterCanvas::paintBackground(QPainter& painter, const QRect& area) const {
    if (scene_) {
        QLinearGradient gradient(area.topLeft(), area.bottomLeft());
        gradient.setColorAt(0.0, QColor::fromRgba(scene_->backgroundTop));
        gradient.setColorAt(1.0, QColor::fromRgba(scene_->backgroundBottom));
        painter.fillRect(area, gradient);
    } else {
        painter.fillRect(area, QColor(252, 253, 255));
    }
}

void RasterCanvas::paintCells(QPainter& painter, const QPoint& origin, int cellSize) const {
    if (scene_) {
        for (const scenes::SceneLayer& layer : scene_->layers) {
            QColor base = QColor::fromRgba(layer.argb);
            for (int y = layer.grid.minY(); y <= layer.grid.maxY(); ++y) {
                for (int x = layer.grid.minX(); x <= layer.grid.maxX(); ++x) {
                    const float value = layer.grid.pixel(x, y);
                    if (value <= 0.0f) continue;
                    QColor color = base;
                    color.setAlphaF(std::clamp(static_cast<double>(value), 0.0, 1.0));
                    const int column = x + layer.grid.width() / 2;
                    const int row = layer.grid.height() / 2 - y;
                    painter.fillRect(origin.x() + column * cellSize,
                                     origin.y() + row * cellSize, cellSize, cellSize, color);
                }
            }
        }
        return;
    }

    if (!grid_) return;
    const QColor ink(21, 101, 192);
    for (int y = grid_->minY(); y <= grid_->maxY(); ++y) {
        for (int x = grid_->minX(); x <= grid_->maxX(); ++x) {
            const float value = grid_->pixel(x, y);
            if (value <= 0.0f) continue;
            QColor color = ink;
            color.setAlphaF(std::clamp(static_cast<double>(value), 0.0, 1.0));
            const int column = x + grid_->width() / 2;
            const int row = grid_->height() / 2 - y;
            painter.fillRect(origin.x() + column * cellSize, origin.y() + row * cellSize,
                             cellSize, cellSize, color);
        }
    }
}

void RasterCanvas::paintPixelBorders(QPainter& painter, const QPoint& origin, int cellSize) const {
    if (cellSize < 6) return;
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    painter.save();
    painter.setPen(QPen(QColor(70, 90, 110, 40), 1));
    for (int column = 0; column <= w; ++column) {
        const int x = origin.x() + column * cellSize;
        painter.drawLine(x, origin.y(), x, origin.y() + h * cellSize);
    }
    for (int row = 0; row <= h; ++row) {
        const int y = origin.y() + row * cellSize;
        painter.drawLine(origin.x(), y, origin.x() + w * cellSize, y);
    }
    painter.restore();
}

void RasterCanvas::paintCoordinateGrid(QPainter& painter, const QPoint& origin, int cellSize) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    const int step = tickStep();
    painter.save();
    painter.setPen(QPen(QColor(60, 120, 170, 105), 1, Qt::DashLine));
    for (int x = -((w / 2) / step) * step; x <= w / 2; x += step) {
        const int column = x + w / 2;
        const int sx = origin.x() + column * cellSize + cellSize / 2;
        painter.drawLine(sx, origin.y(), sx, origin.y() + h * cellSize);
    }
    for (int y = -((h / 2) / step) * step; y <= h / 2; y += step) {
        const int row = h / 2 - y;
        const int sy = origin.y() + row * cellSize + cellSize / 2;
        painter.drawLine(origin.x(), sy, origin.x() + w * cellSize, sy);
    }
    painter.restore();
}

void RasterCanvas::paintAxes(QPainter& painter, const QPoint& origin, int cellSize) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    const int originColumn = w / 2;
    const int originRow = h / 2;
    const double axisX = origin.x() + (originColumn + 0.5) * cellSize;
    const double axisY = origin.y() + (originRow + 0.5) * cellSize;
    const double left = origin.x();
    const double right = origin.x() + w * cellSize;
    const double top = origin.y();
    const double bottom = origin.y() + h * cellSize;

    painter.save();
    painter.setPen(QPen(QColor(198, 40, 40, 210), 2));
    painter.drawLine(QPointF(left, axisY), QPointF(right - 8, axisY));
    painter.drawLine(QPointF(right - 8, axisY), QPointF(right - 16, axisY - 5));
    painter.drawLine(QPointF(right - 8, axisY), QPointF(right - 16, axisY + 5));

    painter.setPen(QPen(QColor(27, 94, 32, 210), 2));
    painter.drawLine(QPointF(axisX, bottom), QPointF(axisX, top + 8));
    painter.drawLine(QPointF(axisX, top + 8), QPointF(axisX - 5, top + 16));
    painter.drawLine(QPointF(axisX, top + 8), QPointF(axisX + 5, top + 16));

    painter.setPen(QColor(120, 30, 30));
    painter.drawText(QPointF(right - 14, axisY - 8), QStringLiteral("X"));
    painter.setPen(QColor(20, 70, 25));
    painter.drawText(QPointF(axisX + 6, top + 16), QStringLiteral("Y"));
    painter.restore();
}

void RasterCanvas::paintLabels(QPainter& painter, const QPoint& origin, int cellSize) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    const int step = tickStep();
    painter.save();
    QFont font = painter.font();
    font.setPointSize(8);
    painter.setFont(font);
    const QFontMetrics metrics(font);
    painter.setPen(QColor(45, 60, 75));

    for (int x = -((w / 2) / step) * step; x <= w / 2; x += step) {
        const int column = x + w / 2;
        const int sx = origin.x() + column * cellSize + cellSize / 2;
        const QString text = QString::number(x);
        painter.drawText(sx - metrics.horizontalAdvance(text) / 2,
                         origin.y() + h * cellSize + metrics.ascent() + 5, text);
    }
    for (int y = -((h / 2) / step) * step; y <= h / 2; y += step) {
        const int row = h / 2 - y;
        const int sy = origin.y() + row * cellSize + cellSize / 2;
        const QString text = QString::number(y);
        painter.drawText(origin.x() - metrics.horizontalAdvance(text) - 7,
                         sy + metrics.ascent() / 2 - 1, text);
    }
    painter.restore();
}

void RasterCanvas::paintMarkers(QPainter& painter, const QPoint& origin, int cellSize) const {
    Q_UNUSED(origin);
    Q_UNUSED(cellSize);
    if (!markersVisible_) return;
    const QPointF a = cellCenter(markerA_.x(), markerA_.y());
    const QPointF b = cellCenter(markerB_.x(), markerB_.y());
    const double radius = std::max(4.0, cellSize_ * 0.45);
    painter.save();
    painter.setPen(QPen(QColor(40, 40, 40), 1.5));
    painter.setBrush(QColor(255, 255, 255, 230));
    painter.drawEllipse(a, radius, radius);
    painter.drawEllipse(b, radius, radius);
    painter.setPen(QColor(30, 30, 30));
    painter.drawText(a + QPointF(-3, 3), QStringLiteral("A"));
    painter.drawText(b + QPointF(-3, 3), QStringLiteral("B"));
    painter.restore();
}

void RasterCanvas::paintRaster(QPainter& painter, const QPoint& origin, int cellSize,
                               bool borders, bool grid, bool axes, bool labels,
                               bool markers) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    if (w <= 0 || h <= 0) return;
    const QRect area(origin, QSize(w * cellSize, h * cellSize));
    paintBackground(painter, area);
    paintCells(painter, origin, cellSize);
    if (borders) paintPixelBorders(painter, origin, cellSize);
    if (grid) paintCoordinateGrid(painter, origin, cellSize);
    if (axes) paintAxes(painter, origin, cellSize);
    if (labels) paintLabels(painter, origin, cellSize);
    if (markers) paintMarkers(painter, origin, cellSize);
}

void RasterCanvas::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.fillRect(rect(), QColor(238, 242, 247));
    paintRaster(painter, QPoint(gridLeft(), gridTop()), cellSize_,
                showPixelBorders_, showCoordinateGrid_, showAxes_, showLabels_, true);
}

void RasterCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        int x = 0;
        int y = 0;
        if (worldAt(event->position(), x, y)) emit cellClicked(x, y);
    }
    QWidget::mousePressEvent(event);
}

void RasterCanvas::mouseMoveEvent(QMouseEvent* event) {
    int x = 0;
    int y = 0;
    if (worldAt(event->position(), x, y)) {
        if (x != hoveredCell_.x() || y != hoveredCell_.y()) {
            hoveredCell_ = QPoint(x, y);
            emit hovered(x, y);
        }
    }
    QWidget::mouseMoveEvent(event);
}

QImage RasterCanvas::renderPicture(int cellSize, bool withGrid, bool withAxes) const {
    const int w = activeWidth(grid_, scene_);
    const int h = activeHeight(grid_, scene_);
    if (w <= 0 || h <= 0) return QImage();
    const int scale = std::clamp(cellSize, 1, 48);
    QImage image(w * scale, h * scale, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    paintRaster(painter, QPoint(0, 0), scale, false, withGrid, withAxes, false, false);
    painter.end();
    return image;
}
