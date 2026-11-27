#pragma once

#include "IRasterTarget.h"

#include <string>
#include <vector>

namespace raster {

enum class Algorithm {
    Step,                 // пошаговый (параметрический) алгоритм
    DDA,                  // цифровой дифференциальный анализатор
    BresenhamLine,        // Брезенхем, отрезок (все 8 октантов)
    BresenhamCircle,      // Брезенхем, окружность (8-кратная симметрия)
    Wu,                   // Ву, сглаженная линия
    CastlePitewayLine,    // Кастл-Питвей: целочисленный код Ротштейна
    CastlePitewayEllipse  // Кастл-Питвей: коническое сечение (эллипс/дуга)
};

const char* algorithmId(Algorithm algorithm);
const char* algorithmTitle(Algorithm algorithm);

class RasterEngine {
public:
    // Все методы принимают только целые координаты и IRasterTarget.
    // Никаких QPainter/QImage/QWidget здесь нет — это требование изоляции
    // рендеринга из задания для группы 10А.

    // 1. Пошаговый (параметрический) алгоритм отрезка.
    //    N = max(|dx|, |dy|), каждая точка: round(x0 + dx*i/N), round(y0 + dy*i/N).
    static void stepLine(int x0, int y0, int x1, int y1, IRasterTarget& target);

    // 2. ЦДА (цифровой дифференциальный анализатор).
    //    Накопление координат: x += dx/N, y += dy/N, затем округление.
    static void ddaLine(int x0, int y0, int x1, int y1, IRasterTarget& target);

    // 3. Брезенхем для отрезка. Обобщён на все 8 октантов,
    //    только целочисленные сложения и сравнения.
    static void bresenhamLine(int x0, int y0, int x1, int y1, IRasterTarget& target);

    // 4. Брезенхем для окружности. Строит 1/8 дуги, остальное — отражениями.
    static void bresenhamCircle(int cx, int cy, int radius, IRasterTarget& target);

    // 5. Алгоритм Ву (сглаживание). Дробная часть пересечения задаёт
    //    интенсивности 1-f и f двух соседних пикселей.
    static void wuLine(int x0, int y0, int x1, int y1, IRasterTarget& target);

    // 6. Кастл-Питвей для отрезка: строит код Ротштейна и идёт по нему.
    static void castlePitewayLine(int x0, int y0, int x1, int y1, IRasterTarget& target);

    // 7. Целочисленное коническое сечение (эллипс/дуга) в духе Кастла-Питвея.
    static void conicEllipse(int cx, int cy, int rx, int ry, IRasterTarget& target);

    // Вспомогательный шаг для Кастла-Питвея: код Ротштейна (S — шаг вдоль
    // главной оси, D — диагональный шаг) для первого октанта, major >= minor >= 0.
    // Открыт для тестов и для пошагового объяснения в отчёте.
    static std::vector<char> castlePitewayCode(int major, int minor);
};

} // namespace raster
