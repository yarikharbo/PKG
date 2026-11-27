#pragma once

#include "IRasterTarget.h"

#include <vector>

// Виртуальный растр: обычный двумерный массив чисел.
// Пиксель (x, y) — это квадрат размером 1x1, центр которого находится
// в точке (x, y). Начало координат (0, 0) лежит в центре массива,
// ось Y направлена вверх (как принято в математике).
class VirtualGrid final : public IRasterTarget {
public:
    VirtualGrid(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }

    // Индекс столбца/строки массива для мировых координат.
    int columnForX(int x) const { return x + originX_; }
    int rowForY(int y) const { return originY_ - y; }
    int xForColumn(int column) const { return column - originX_; }
    int yForRow(int row) const { return originY_ - row; }

    int minX() const { return -originX_; }
    int maxX() const { return width_ - 1 - originX_; }
    int minY() const { return originY_ - (height_ - 1); }
    int maxY() const { return originY_; }

    void clear();
    void setPixel(int x, int y, double intensity) override;
    float pixel(int x, int y) const;

    void fillRect(int x0, int y0, int x1, int y1, double intensity = 1.0);
    void fillCircle(int cx, int cy, int radius, double intensity = 1.0);

    int coveredPixels() const;
    double totalInk() const;

private:
    bool insideCell(int column, int row) const {
        return column >= 0 && column < width_ && row >= 0 && row < height_;
    }

    int width_ = 0;
    int height_ = 0;
    int originX_ = 0;
    int originY_ = 0;
    std::vector<float> data_;
};
