#include "RasterEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace raster {
namespace {

// Вспомогательные функции для алгоритмов.
int signOf(int value) {
    return (value > 0) - (value < 0);
}

// Ставит 8 симметричных точек окружности: (±x, ±y) и (±y, ±x).
void plotSymmetric8(IRasterTarget& target, int cx, int cy, int x, int y) {
    target.setPixel(cx + x, cy + y, 1.0);
    target.setPixel(cx - x, cy + y, 1.0);
    target.setPixel(cx + x, cy - y, 1.0);
    target.setPixel(cx - x, cy - y, 1.0);
    target.setPixel(cx + y, cy + x, 1.0);
    target.setPixel(cx - y, cy + x, 1.0);
    target.setPixel(cx + y, cy - x, 1.0);
    target.setPixel(cx - y, cy - x, 1.0);
}

} // namespace

const char* algorithmId(Algorithm algorithm) {
    switch (algorithm) {
    case Algorithm::Step: return "step";
    case Algorithm::DDA: return "dda";
    case Algorithm::BresenhamLine: return "bresenham_line";
    case Algorithm::BresenhamCircle: return "bresenham_circle";
    case Algorithm::Wu: return "wu";
    case Algorithm::CastlePitewayLine: return "castle_line";
    case Algorithm::CastlePitewayEllipse: return "castle_ellipse";
    }
    return "step";
}

const char* algorithmTitle(Algorithm algorithm) {
    switch (algorithm) {
    case Algorithm::Step: return "Пошаговый алгоритм";
    case Algorithm::DDA: return "Алгоритм ЦДА (DDA)";
    case Algorithm::BresenhamLine: return "Брезенхем: отрезок";
    case Algorithm::BresenhamCircle: return "Брезенхем: окружность";
    case Algorithm::Wu: return "Ву: сглаженная линия";
    case Algorithm::CastlePitewayLine: return "Кастл-Питвей: отрезок (код Ротштейна)";
    case Algorithm::CastlePitewayEllipse: return "Кастл-Питвей: коническое сечение (эллипс)";
    }
    return "Алгоритм";
}

// ===========================================================================
// 1. ПОШАГОВЫЙ (ПАРАМЕТРИЧЕСКИЙ) АЛГОРИТМ ОТРЕЗКА
//    Вычисляет N = max(|dx|, |dy|) шагов и для каждого i берёт
//    x = round(x0 + dx*i/N), y = round(y0 + dy*i/N).
// ===========================================================================
void RasterEngine::stepLine(int x0, int y0, int x1, int y1, IRasterTarget& target) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int steps = std::max(std::abs(dx), std::abs(dy));
    if (steps == 0) {
        target.setPixel(x0, y0, 1.0);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const int x = static_cast<int>(std::lround(x0 + dx * t));
        const int y = static_cast<int>(std::lround(y0 + dy * t));
        target.setPixel(x, y, 1.0);
    }
}

// ===========================================================================
// 2. ЦДА — ЦИФРОВОЙ ДИФФЕРЕНЦИАЛЬНЫЙ АНАЛИЗАТОР
//    Один раз считает xInc = dx/N, yInc = dy/N, затем накапливает
//    координаты сложением и округляет их на каждом шаге.
// ===========================================================================
void RasterEngine::ddaLine(int x0, int y0, int x1, int y1, IRasterTarget& target) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int steps = std::max(std::abs(dx), std::abs(dy));
    if (steps == 0) {
        target.setPixel(x0, y0, 1.0);
        return;
    }
    const double xInc = static_cast<double>(dx) / steps;
    const double yInc = static_cast<double>(dy) / steps;
    double x = x0;
    double y = y0;
    for (int i = 0; i <= steps; ++i) {
        target.setPixel(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)), 1.0);
        x += xInc;
        y += yInc;
    }
}

// ===========================================================================
// 3. АЛГОРИТМ БРЕЗЕНХЕМА ДЛЯ ОТРЕЗКА (все 8 октантов)
//    Направления sx, sy задаются знаками dx, dy. Ошибка e обновляется
//    только целочисленными сложениями, делений и вещественных чисел нет.
// ===========================================================================
void RasterEngine::bresenhamLine(int x0, int y0, int x1, int y1, IRasterTarget& target) {
    // Обобщённый вариант: работает во всех восьми октантах.
    const int dx = std::abs(x1 - x0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = (y0 < y1) ? 1 : -1;
    int error = dx + dy;

    for (;;) {
        target.setPixel(x0, y0, 1.0);
        if (x0 == x1 && y0 == y1) break;
        const int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x0 += sx;
        }
        if (twice <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

// ===========================================================================
// 4. АЛГОРИТМ БРЕЗЕНХЕМА ДЛЯ ОКРУЖНОСТИ
//    Строится только одна восьмая часть; остальные 7 дуг получаются
//    отражениями (plotSymmetric8). Решение d = 3 - 2r — целочисленное.
// ===========================================================================
void RasterEngine::bresenhamCircle(int cx, int cy, int radius, IRasterTarget& target) {
    if (radius < 0) radius = -radius;
    if (radius == 0) {
        target.setPixel(cx, cy, 1.0);
        return;
    }
    int x = 0;
    int y = radius;
    int decision = 3 - 2 * radius;
    while (x <= y) {
        plotSymmetric8(target, cx, cy, x, y);
        if (decision < 0) {
            decision += 4 * x + 6;
        } else {
            decision += 4 * (x - y) + 10;
            --y;
        }
        ++x;
    }
}

// ===========================================================================
// 5. АЛГОРИТМ ВУ (СГЛАЖИВАНИЕ ЛИНИИ)
//    Для каждого столбца берётся точное пересечение y'. Дробная часть
//    f = y' - floor(y') даёт интенсивности 1-f (нижний) и f (верхний).
// ===========================================================================
void RasterEngine::wuLine(int x0, int y0, int x1, int y1, IRasterTarget& target) {
    // Честное сглаживание Ву: дробная часть пересечения со столбцом
    // задаёт прозрачность двух соседних пикселей.
    if (x0 == x1 && y0 == y1) {
        target.setPixel(x0, y0, 1.0);
        return;
    }

    const bool steep = std::abs(y1 - y0) > std::abs(x1 - x0);
    auto plot = [&](int x, int y, double intensity) {
        if (steep) {
            target.setPixel(y, x, intensity);
        } else {
            target.setPixel(x, y, intensity);
        }
    };

    if (steep) {
        std::swap(x0, y0);
        std::swap(x1, y1);
    }
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }

    const int dx = x1 - x0;
    const double dy = y1 - y0;
    const double gradient = (dx == 0) ? 0.0 : dy / static_cast<double>(dx);

    double intery = y0;
    for (int x = x0; x <= x1; ++x) {
        const int y = static_cast<int>(std::floor(intery));
        const double fraction = intery - y;
        plot(x, y, 1.0 - fraction);
        plot(x, y + 1, fraction);
        intery += gradient;
    }
}

// ===========================================================================
// 6. КАСТЛ-ПИТВЕЙ: ПОСТРОЕНИЕ КОДА РОТШТЕЙНА (вспомогательный шаг)
//    Для первого октанта (major >= minor >= 0) сближает нижнее m1 = S
//    и верхнее m2 = D приближения, пока x и y не станут равны.
// ===========================================================================
std::vector<char> RasterEngine::castlePitewayCode(int major, int minor) {
    // Код Ротштейна для первого октанта, major >= minor >= 0.
    // S — шаг вдоль главной оси, D — диагональный шаг.
    if (major < 0) major = -major;
    if (minor < 0) minor = -minor;
    if (minor > major) std::swap(major, minor);

    std::vector<char> result;
    if (major == 0) return result;
    if (minor == 0) {
        result.assign(static_cast<size_t>(major), 'S');
        return result;
    }
    if (minor == major) {
        result.assign(static_cast<size_t>(major), 'D');
        return result;
    }

    std::vector<char> lower{'S'}; // m1, приближение снизу
    std::vector<char> upper{'D'}; // m2, приближение сверху
    int x = major - minor;
    int y = minor;

    std::vector<char> next;
    while (x != y) {
        if (x > y) {
            // m2 := m1 (+) ~m2, x := x - y
            next.clear();
            next.reserve(lower.size() + upper.size());
            next.insert(next.end(), lower.begin(), lower.end());
            next.insert(next.end(), upper.rbegin(), upper.rend());
            upper.swap(next);
            x -= y;
        } else {
            // m1 := m2 (+) ~m1, y := y - x
            next.clear();
            next.reserve(lower.size() + upper.size());
            next.insert(next.end(), upper.begin(), upper.end());
            next.insert(next.end(), lower.rbegin(), lower.rend());
            lower.swap(next);
            y -= x;
        }
    }

    // Результат: (m2 (+) ~m1), повторённый x раз.
    std::vector<char> block;
    block.reserve(lower.size() + upper.size());
    block.insert(block.end(), upper.begin(), upper.end());
    block.insert(block.end(), lower.rbegin(), lower.rend());
    result.reserve(block.size() * static_cast<size_t>(x));
    for (int i = 0; i < x; ++i) result.insert(result.end(), block.begin(), block.end());
    return result;
}

// ===========================================================================
// 7. КАСТЛ-ПИТВЕЙ ДЛЯ ОТРЕЗКА
//    Переводит отрезок в первый октант (обмен осей и знаки), получает код
//    Ротштейна и идёт по нему: S — шаг вдоль главной оси, D — диагональ.
// ===========================================================================
void RasterEngine::castlePitewayLine(int x0, int y0, int x1, int y1, IRasterTarget& target) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int adx = std::abs(dx);
    const int ady = std::abs(dy);
    const bool steep = ady > adx;
    const int major = steep ? ady : adx;
    const int minor = steep ? adx : ady;
    const int sx = signOf(dx);
    const int sy = signOf(dy);

    const std::vector<char> code = castlePitewayCode(major, minor);
    auto plot = [&](int alongMajor, int alongMinor) {
        if (steep) {
            target.setPixel(x0 + sx * alongMinor, y0 + sy * alongMajor, 1.0);
        } else {
            target.setPixel(x0 + sx * alongMajor, y0 + sy * alongMinor, 1.0);
        }
    };

    plot(0, 0);
    int alongMajor = 0;
    int alongMinor = 0;
    for (char step : code) {
        ++alongMajor;
        if (step == 'D') ++alongMinor;
        plot(alongMajor, alongMinor);
    }
}

// ===========================================================================
// 8. ЦЕЛОЧИСЛЕННОЕ КОНИЧЕСКОЕ СЕЧЕНИЕ (ЭЛЛИПС / ДУГА)
//    Обобщение идеи Кастла-Питвея на кривые: ошибка уравнения эллипса
//    обновляется только сложениями, точки отражаются в 4 квадранта.
//    При rx = ry получается окружность.
// ===========================================================================
void RasterEngine::conicEllipse(int cx, int cy, int rx, int ry, IRasterTarget& target) {
    // Целочисленный алгоритм конического сечения (эллипса/дуги).
    // В нём нет умножений координат на каждом шаге: ошибка меняется
    // только сложениями, как в алгоритме Брезенхема.
    rx = std::abs(rx);
    ry = std::abs(ry);
    if (rx == 0 && ry == 0) {
        target.setPixel(cx, cy, 1.0);
        return;
    }
    if (rx == 0) {
        target.setPixel(cx, cy - ry, 1.0);
        target.setPixel(cx, cy + ry, 1.0);
        return;
    }
    if (ry == 0) {
        target.setPixel(cx - rx, cy, 1.0);
        target.setPixel(cx + rx, cy, 1.0);
        return;
    }

    // Очень узкие эллипсы (ширина 1–4 пикселя) — вырожденный случай:
    // срединный алгоритм на такой сетке может «увести» боковые точки далеко
    // от кривой. Рисуем длинную ось и крайние точки явно.
    if (rx <= 2 && ry <= 2) {
        if (rx == ry) {
            bresenhamCircle(cx, cy, rx, target);
        } else {
            target.setPixel(cx, cy, 1.0);
            target.setPixel(cx + rx, cy, 1.0);
            target.setPixel(cx - rx, cy, 1.0);
            target.setPixel(cx, cy + ry, 1.0);
            target.setPixel(cx, cy - ry, 1.0);
        }
        return;
    }
    if (rx <= 2) {
        for (int y = -ry; y <= ry; ++y) {
            const double t = 1.0 - static_cast<double>(y * y) / static_cast<double>(ry * ry);
            const int x = static_cast<int>(std::lround(rx * std::sqrt(std::max(0.0, t))));
            target.setPixel(cx + x, cy + y, 1.0);
            target.setPixel(cx - x, cy + y, 1.0);
        }
        return;
    }
    if (ry <= 2) {
        for (int x = -rx; x <= rx; ++x) {
            const double t = 1.0 - static_cast<double>(x * x) / static_cast<double>(rx * rx);
            const int y = static_cast<int>(std::lround(ry * std::sqrt(std::max(0.0, t))));
            target.setPixel(cx + x, cy + y, 1.0);
            target.setPixel(cx + x, cy - y, 1.0);
        }
        return;
    }

    long long left = cx - rx;
    long long right = cx + rx;
    long long top = cy - ry;
    long long bottom = cy + ry;

    const long long a = std::abs(right - left);
    const long long b = std::abs(bottom - top);
    long long bOdd = b & 1;
    long long dx = 4 * (1 - a) * b * b;
    long long dy = 4 * (bOdd + 1) * a * a;
    long long error = dx + dy + bOdd * a * a;

    if (left > right) {
        left = right;
        right += a;
    }
    if (top > bottom) top = bottom;
    top += (b + 1) / 2;
    bottom = top - bOdd;

    const long long aStep = 8 * a * a;
    const long long bStep = 8 * b * b;

    do {
        target.setPixel(static_cast<int>(right), static_cast<int>(top), 1.0);
        target.setPixel(static_cast<int>(left), static_cast<int>(top), 1.0);
        target.setPixel(static_cast<int>(left), static_cast<int>(bottom), 1.0);
        target.setPixel(static_cast<int>(right), static_cast<int>(bottom), 1.0);

        const long long twice = 2 * error;
        if (twice <= dy) {
            ++top;
            --bottom;
            dy += aStep;
            error += dy;
        }
        if (twice >= dx || 2 * error > dy) {
            ++left;
            --right;
            dx += bStep;
            error += dx;
        }
    } while (left <= right);

    auto setInside = [&](long long x, long long y) {
        if (std::llabs(x - cx) <= rx && std::llabs(y - cy) <= ry) {
            target.setPixel(static_cast<int>(x), static_cast<int>(y), 1.0);
        }
    };
    while (top - bottom < b) {
        setInside(left - 1, top);
        setInside(right + 1, top);
        ++top;
        setInside(left - 1, bottom);
        setInside(right + 1, bottom);
        --bottom;
    }

    // Крайние точки осей полезно поставить явно: у очень узких эллипсов
    // (rx = 1) серединный цикл может остановиться раньше, чем дойдёт до них.
    target.setPixel(cx + rx, cy, 1.0);
    target.setPixel(cx - rx, cy, 1.0);
    target.setPixel(cx, cy + ry, 1.0);
    target.setPixel(cx, cy - ry, 1.0);
}

} // namespace raster
