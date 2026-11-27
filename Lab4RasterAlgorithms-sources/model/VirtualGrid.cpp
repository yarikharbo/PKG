#include "VirtualGrid.h"

#include <algorithm>
#include <cmath>

VirtualGrid::VirtualGrid(int width, int height)
    : width_(std::max(1, width)),
      height_(std::max(1, height)),
      originX_(width_ / 2),
      originY_(height_ / 2),
      data_(static_cast<size_t>(width_) * static_cast<size_t>(height_), 0.0f) {}

void VirtualGrid::clear() {
    std::fill(data_.begin(), data_.end(), 0.0f);
}

void VirtualGrid::setPixel(int x, int y, double intensity) {
    const int column = columnForX(x);
    const int row = rowForY(y);
    if (!insideCell(column, row)) return;

    const float value = static_cast<float>(std::clamp(intensity, 0.0, 1.0));
    float& cell = data_[static_cast<size_t>(row) * static_cast<size_t>(width_) + static_cast<size_t>(column)];
    // Накопление «по максимуму»: пересекающиеся сглаженные линии
    // не дают яркость больше 1 и не портят картинку.
    if (value > cell) cell = value;
}

float VirtualGrid::pixel(int x, int y) const {
    const int column = columnForX(x);
    const int row = rowForY(y);
    if (!insideCell(column, row)) return 0.0f;
    return data_[static_cast<size_t>(row) * static_cast<size_t>(width_) + static_cast<size_t>(column)];
}

void VirtualGrid::fillRect(int x0, int y0, int x1, int y1, double intensity) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    x0 = std::max(x0, minX());
    x1 = std::min(x1, maxX());
    y0 = std::max(y0, minY());
    y1 = std::min(y1, maxY());
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) setPixel(x, y, intensity);
    }
}

void VirtualGrid::fillCircle(int cx, int cy, int radius, double intensity) {
    if (radius < 0) return;
    const int r2 = radius * radius;
    for (int dy = -radius; dy <= radius; ++dy) {
        int dx = static_cast<int>(std::floor(std::sqrt(static_cast<double>(r2 - dy * dy))));
        fillRect(cx - dx, cy + dy, cx + dx, cy + dy, intensity);
    }
}

int VirtualGrid::coveredPixels() const {
    int count = 0;
    for (float value : data_) {
        if (value > 0.0f) ++count;
    }
    return count;
}

double VirtualGrid::totalInk() const {
    double sum = 0.0;
    for (float value : data_) sum += value;
    return sum;
}
