#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace bench {

struct Timing {
    std::string algorithm;
    long long primitives = 0;
    long long pixels = 0;
    double ms = 0.0;
};

struct Series {
    std::string title;
    std::vector<std::pair<double, double>> points; // (x, y)
};

struct Report {
    std::vector<Timing> lineStress;
    std::vector<Timing> circleStress;
    std::vector<Series> lineCountSeries;
    std::vector<Series> lineLengthSeries;
    std::vector<Series> circleCountSeries;
    double totalMs = 0.0;
};

using Progress = std::function<void(int percent, const std::string& stage)>;

// Полный стресс-тест из задания: 100 000 отрезков во всех 8 октантах
// и 50 000 окружностей разного радиуса.
Report runStress(const Progress& progress = {});

// Серии для графиков: время от количества примитивов и от длины линии.
Report runCharts(const Progress& progress = {});

} // namespace bench
