#pragma once

#include "DemoScenes.h"
#include "VirtualGrid.h"

#include <QImage>
#include <QPoint>
#include <QWidget>

class RasterCanvas : public QWidget {
    Q_OBJECT

public:
    explicit RasterCanvas(QWidget* parent = nullptr);

    void setGrid(const VirtualGrid* grid);
    void setScene(const scenes::Scene* scene);

    int cellSize() const { return cellSize_; }
    void setCellSize(int cellSize);

    void setShowPixelBorders(bool show);
    void setShowCoordinateGrid(bool show);
    void setShowAxes(bool show);
    void setShowLabels(bool show);

    void setMarkers(bool visible, const QPoint& a, const QPoint& b);

    QImage renderPicture(int cellSize, bool withGrid, bool withAxes) const;

signals:
    void cellClicked(int x, int y);
    void hovered(int x, int y);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    QSize totalSize() const;
    void updateGeometryForZoom();
    QPointF cellCenter(int x, int y) const;
    QRectF cellRect(int x, int y) const;
    bool worldAt(const QPointF& position, int& x, int& y) const;
    int gridLeft() const;
    int gridTop() const;
    int gridWidth() const;
    int gridHeight() const;
    int tickStep() const;

    void paintBackground(QPainter& painter, const QRect& area) const;
    void paintCells(QPainter& painter, const QPoint& origin, int cellSize) const;
    void paintPixelBorders(QPainter& painter, const QPoint& origin, int cellSize) const;
    void paintCoordinateGrid(QPainter& painter, const QPoint& origin, int cellSize) const;
    void paintAxes(QPainter& painter, const QPoint& origin, int cellSize) const;
    void paintLabels(QPainter& painter, const QPoint& origin, int cellSize) const;
    void paintMarkers(QPainter& painter, const QPoint& origin, int cellSize) const;
    void paintRaster(QPainter& painter, const QPoint& origin, int cellSize,
                     bool borders, bool grid, bool axes, bool labels, bool markers) const;

    const VirtualGrid* grid_ = nullptr;
    const scenes::Scene* scene_ = nullptr;
    int cellSize_ = 3;
    bool showPixelBorders_ = true;
    bool showCoordinateGrid_ = true;
    bool showAxes_ = true;
    bool showLabels_ = true;
    bool markersVisible_ = false;
    QPoint markerA_;
    QPoint markerB_;
    QPoint hoveredCell_{-9999, -9999};
    static constexpr int kMarginLeft = 54;
    static constexpr int kMarginTop = 22;
    static constexpr int kMarginRight = 22;
    static constexpr int kMarginBottom = 38;
};
