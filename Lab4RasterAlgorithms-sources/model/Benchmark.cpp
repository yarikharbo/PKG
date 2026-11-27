#include "Benchmark.h"

#include "RasterEngine.h"
#include "VirtualGrid.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>

namespace bench {
namespace {

constexpr int kGridWidth = 801;
constexpr int kGridHeight = 601;
constexpr double kPi = 3.14159265358979323846;

struct Segment {
    int x0, y0, x1, y1;
};

struct Circle {
    int cx, cy, r;
};

const std::vector<raster::Algorithm>& lineAlgorithms() {
    static const std::vector<raster::Algorithm> list = {
        raster::Algorithm::Step,
        raster::Algorithm::DDA,
        raster::Algorithm::BresenhamLine,
        raster::Algorithm::Wu,
        raster::Algorithm::CastlePitewayLine,
    };
    return list;
}

const std::vector<raster::Algorithm>& circleAlgorithms() {
    static const std::vector<raster::Algorithm> list = {
        raster::Algorithm::BresenhamCircle,
        raster::Algorithm::CastlePitewayEllipse,
    };
    return list;
}

std::vector<Segment> makeSegments(int count, int maxLength, std::uint32_t seed,
                                  bool exactLength = false) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> fraction(0.0, 1.0);
    std::uniform_int_distribution<int> lengthDist(3, std::max(3, maxLength));
    std::uniform_int_distribution<int> startX(-300, 300);
    std::uniform_int_distribution<int> startY(-220, 220);

    std::vector<Segment> result;
    result.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        // По очереди обходим все восемь октантов.
        const int octant = i % 8;
        const double angle = (octant * 45.0 + 1.0 + 43.0 * fraction(rng)) * kPi / 180.0;
        const int length = exactLength ? maxLength : lengthDist(rng);
        const int dx = static_cast<int>(std::lround(std::cos(angle) * length));
        const int dy = static_cast<int>(std::lround(std::sin(angle) * length));
        int x0 = startX(rng);
        int y0 = startY(rng);
        int x1 = x0 + dx;
        int y1 = y0 + dy;
        // Если конец вышел за поле, сдвигаем весь отрезок внутрь.
        if (x1 > 390) { x0 -= x1 - 390; x1 = 390; }
        if (x1 < -390) { x0 += -390 - x1; x1 = -390; }
        if (y1 > 290) { y0 -= y1 - 290; y1 = 290; }
        if (y1 < -290) { y0 += -290 - y1; y1 = -290; }
        result.push_back({x0, y0, x1, y1});
    }
    return result;
}

std::vector<Segment> makeSunSegments(int count, int maxLength, std::uint32_t seed) {
    // «Солнце»/веер: все отрезки выходят из окрестности центра в случайных
    // направлениях, поэтому заведомо присутствуют все 8 октантов.
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> angleDist(0.0, 2.0 * kPi);
    std::uniform_int_distribution<int> lengthDist(12, maxLength);
    std::uniform_int_distribution<int> jitter(-6, 6);

    std::vector<Segment> result;
    result.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const double angle = angleDist(rng);
        const int length = lengthDist(rng);
        const int x0 = jitter(rng);
        const int y0 = jitter(rng);
        const int x1 = x0 + static_cast<int>(std::lround(std::cos(angle) * length));
        const int y1 = y0 + static_cast<int>(std::lround(std::sin(angle) * length));
        result.push_back({x0, y0, x1, y1});
    }
    return result;
}

std::vector<Circle> makeCircles(int count, std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> cxDist(-260, 260);
    std::uniform_int_distribution<int> cyDist(-180, 180);
    std::uniform_int_distribution<int> radiusDist(1, 110);
    std::vector<Circle> result;
    result.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        result.push_back({cxDist(rng), cyDist(rng), radiusDist(rng)});
    }
    return result;
}

void drawSegments(raster::Algorithm algorithm, const std::vector<Segment>& segments,
                  VirtualGrid& grid) {
    for (const Segment& s : segments) {
        switch (algorithm) {
        case raster::Algorithm::Step:
            raster::RasterEngine::stepLine(s.x0, s.y0, s.x1, s.y1, grid);
            break;
        case raster::Algorithm::DDA:
            raster::RasterEngine::ddaLine(s.x0, s.y0, s.x1, s.y1, grid);
            break;
        case raster::Algorithm::BresenhamLine:
            raster::RasterEngine::bresenhamLine(s.x0, s.y0, s.x1, s.y1, grid);
            break;
        case raster::Algorithm::Wu:
            raster::RasterEngine::wuLine(s.x0, s.y0, s.x1, s.y1, grid);
            break;
        case raster::Algorithm::CastlePitewayLine:
            raster::RasterEngine::castlePitewayLine(s.x0, s.y0, s.x1, s.y1, grid);
            break;
        default:
            break;
        }
    }
}

void drawCircles(raster::Algorithm algorithm, const std::vector<Circle>& circles,
                 VirtualGrid& grid) {
    for (const Circle& c : circles) {
        if (algorithm == raster::Algorithm::BresenhamCircle) {
            raster::RasterEngine::bresenhamCircle(c.cx, c.cy, c.r, grid);
        } else {
            raster::RasterEngine::conicEllipse(c.cx, c.cy, c.r, c.r, grid);
        }
    }
}

template <typename F>
double measureMs(F&& function, int repeats) {
    double best = 1e100;
    for (int r = 0; r < repeats; ++r) {
        const auto start = std::chrono::steady_clock::now();
        function();
        const auto finish = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(finish - start).count();
        best = std::min(best, ms);
    }
    return best;
}

template <typename F, typename P>
double measureMsPrepared(F&& function, P&& prepare, int repeats) {
    double best = 1e100;
    for (int r = 0; r < repeats; ++r) {
        prepare();
        const auto start = std::chrono::steady_clock::now();
        function();
        const auto finish = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(finish - start).count();
        best = std::min(best, ms);
    }
    return best;
}

Timing measureLines(raster::Algorithm algorithm, const std::vector<Segment>& segments,
                    int repeats) {
    VirtualGrid grid(kGridWidth, kGridHeight);
    double best = 1e100;
    for (int r = 0; r < repeats; ++r) {
        grid.clear();
        const auto start = std::chrono::steady_clock::now();
        drawSegments(algorithm, segments, grid);
        const auto finish = std::chrono::steady_clock::now();
        best = std::min(best,
                        std::chrono::duration<double, std::milli>(finish - start).count());
    }
    Timing timing;
    timing.algorithm = raster::algorithmTitle(algorithm);
    timing.primitives = static_cast<long long>(segments.size());
    timing.pixels = grid.coveredPixels();
    timing.ms = best;
    return timing;
}

Timing measureCircles(raster::Algorithm algorithm, const std::vector<Circle>& circles,
                      int repeats) {
    VirtualGrid grid(kGridWidth, kGridHeight);
    double best = 1e100;
    for (int r = 0; r < repeats; ++r) {
        grid.clear();
        const auto start = std::chrono::steady_clock::now();
        drawCircles(algorithm, circles, grid);
        const auto finish = std::chrono::steady_clock::now();
        best = std::min(best,
                        std::chrono::duration<double, std::milli>(finish - start).count());
    }
    Timing timing;
    timing.algorithm = raster::algorithmTitle(algorithm);
    timing.primitives = static_cast<long long>(circles.size());
    timing.pixels = grid.coveredPixels();
    timing.ms = best;
    return timing;
}

void reportProgress(const Progress& progress, int percent, const std::string& stage) {
    if (progress) progress(percent, stage);
}

} // namespace

Report runStress(const Progress& progress) {
    Report report;
    reportProgress(progress, 2, "Подготовка веера из 100 000 отрезков и 50 000 окружностей");

    const std::vector<Segment> segments = makeSunSegments(100000, 260, 20261113u);
    const std::vector<Circle> circles = makeCircles(50000, 20261113u);

    const auto& lines = lineAlgorithms();
    for (size_t i = 0; i < lines.size(); ++i) {
        reportProgress(progress, 5 + static_cast<int>(i * 60 / lines.size()),
                       std::string("Отрезки: ") + raster::algorithmTitle(lines[i]));
        report.lineStress.push_back(measureLines(lines[i], segments, 3));
    }

    const auto& circleAlgos = circleAlgorithms();
    for (size_t i = 0; i < circleAlgos.size(); ++i) {
        reportProgress(progress, 70 + static_cast<int>(i * 25 / circleAlgos.size()),
                       std::string("Окружности: ") + raster::algorithmTitle(circleAlgos[i]));
        report.circleStress.push_back(measureCircles(circleAlgos[i], circles, 3));
    }

    for (const Timing& t : report.lineStress) report.totalMs += t.ms;
    for (const Timing& t : report.circleStress) report.totalMs += t.ms;
    reportProgress(progress, 100, "Готово");
    return report;
}

Report runCharts(const Progress& progress) {
    Report report;
    const std::vector<int> counts = {1000, 2000, 5000, 10000, 20000, 50000, 100000};
    const std::vector<int> lengths = {2, 4, 8, 16, 32, 64, 128, 256};
    const std::vector<int> circleCounts = {500, 1000, 2000, 5000, 10000, 20000, 50000};

    const auto& lines = lineAlgorithms();
    for (size_t algoIndex = 0; algoIndex < lines.size(); ++algoIndex) {
        Series countSeries;
        countSeries.title = raster::algorithmTitle(lines[algoIndex]);
        for (int count : counts) {
            const std::vector<Segment> segments =
                makeSegments(count, 160, 1000u + static_cast<std::uint32_t>(count));
            VirtualGrid grid(kGridWidth, kGridHeight);
            const double ms = measureMsPrepared(
                [&]() { drawSegments(lines[algoIndex], segments, grid); },
                [&]() { grid.clear(); }, 3);
            countSeries.points.emplace_back(count, ms);
        }
        report.lineCountSeries.push_back(countSeries);
        reportProgress(progress, 5 + static_cast<int>((algoIndex + 1) * 40 / lines.size()),
                       std::string("График количества: ") + raster::algorithmTitle(lines[algoIndex]));
    }

    for (size_t algoIndex = 0; algoIndex < lines.size(); ++algoIndex) {
        Series lengthSeries;
        lengthSeries.title = raster::algorithmTitle(lines[algoIndex]);
        for (int length : lengths) {
            const std::vector<Segment> segments =
                makeSegments(4000, length, 2000u + static_cast<std::uint32_t>(length), true);
            VirtualGrid grid(kGridWidth, kGridHeight);
            const double ms = measureMsPrepared(
                [&]() { drawSegments(lines[algoIndex], segments, grid); },
                [&]() { grid.clear(); }, 3);
            lengthSeries.points.emplace_back(length, ms * 1000.0 / 4000.0);
        }
        report.lineLengthSeries.push_back(lengthSeries);
        reportProgress(progress, 50 + static_cast<int>((algoIndex + 1) * 25 / lines.size()),
                       std::string("График длины: ") + raster::algorithmTitle(lines[algoIndex]));
    }

    const auto& circleAlgos = circleAlgorithms();
    for (size_t algoIndex = 0; algoIndex < circleAlgos.size(); ++algoIndex) {
        Series series;
        series.title = raster::algorithmTitle(circleAlgos[algoIndex]);
        for (int count : circleCounts) {
            const std::vector<Circle> circles =
                makeCircles(count, 3000u + static_cast<std::uint32_t>(count));
            VirtualGrid grid(kGridWidth, kGridHeight);
            const double ms = measureMsPrepared(
                [&]() { drawCircles(circleAlgos[algoIndex], circles, grid); },
                [&]() { grid.clear(); }, 3);
            series.points.emplace_back(count, ms);
        }
        report.circleCountSeries.push_back(series);
        reportProgress(progress, 80 + static_cast<int>((algoIndex + 1) * 18 / circleAlgos.size()),
                       std::string("График окружностей: ") + raster::algorithmTitle(circleAlgos[algoIndex]));
    }

    for (const Timing& t : report.lineStress) report.totalMs += t.ms;
    for (const Timing& t : report.circleStress) report.totalMs += t.ms;
    reportProgress(progress, 100, "Графики готовы");
    return report;
}

} // namespace bench
