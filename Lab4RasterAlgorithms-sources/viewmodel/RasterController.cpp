#include "RasterController.h"

#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QtConcurrent>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>

namespace {

QString row(const QStringList& cells) {
    QString html = QStringLiteral("<tr>");
    for (const QString& cell : cells) {
        html += QStringLiteral("<td style='padding:2px 8px;border-bottom:1px solid #ddd;'>") +
                cell + QStringLiteral("</td>");
    }
    html += QStringLiteral("</tr>");
    return html;
}

QString tableHead(const QStringList& titles) {
    QString html = QStringLiteral("<table cellspacing='0' cellpadding='0' style='border-collapse:collapse;'>");
    html += QStringLiteral("<tr style='background:#eef3f8;font-weight:bold;'>");
    for (const QString& title : titles) {
        html += QStringLiteral("<td style='padding:3px 8px;'>") + title + QStringLiteral("</td>");
    }
    html += QStringLiteral("</tr>");
    return html;
}

QString pointsLine(const QString& title, const QVector<QPoint>& points) {
    QStringList parts;
    const int show = std::min(18, static_cast<int>(points.size()));
    for (int i = 0; i < show; ++i) {
        parts << QStringLiteral("(%1, %2)").arg(points[i].x()).arg(points[i].y());
    }
    if (points.size() > show) parts << QStringLiteral("…");
    return QStringLiteral("<p><b>%1:</b> <code>%2</code></p>").arg(title, parts.join(QStringLiteral(" → ")));
}

QString codePoints(const std::vector<char>& code, int x0, int y0, int sx, int sy, bool steep) {
    QVector<QPoint> points;
    int major = 0;
    int minor = 0;
    auto add = [&]() {
        if (steep) {
            points.push_back(QPoint(x0 + sx * minor, y0 + sy * major));
        } else {
            points.push_back(QPoint(x0 + sx * major, y0 + sy * minor));
        }
    };
    add();
    for (char step : code) {
        ++major;
        if (step == 'D') ++minor;
        add();
    }
    return pointsLine(QStringLiteral("Пиксели по коду"), points);
}

} // namespace

RasterController::RasterController(QObject* parent)
    : QObject(parent),
      watcher_(new QFutureWatcher<bench::Report>(this)),
      progressTimer_(new QTimer(this)) {
    qRegisterMetaType<bench::Report>("bench::Report");
    connect(watcher_, &QFutureWatcher<bench::Report>::finished,
            this, &RasterController::handleBenchmarkFinished);
    progressTimer_->setInterval(120);
    connect(progressTimer_, &QTimer::timeout, this, &RasterController::pollBenchmarkProgress);
}

RasterController::~RasterController() {
    if (watcher_ && watcher_->isRunning()) {
        watcher_->cancel();
        watcher_->waitForFinished();
    }
}

void RasterController::setParams(const Params& params) {
    params_ = params;
}

void RasterController::setAlgorithm(raster::Algorithm algorithm) {
    algorithm_ = algorithm;
}

void RasterController::draw() {
    grid_.clear();
    const auto start = std::chrono::steady_clock::now();
    switch (algorithm_) {
    case raster::Algorithm::Step:
        raster::RasterEngine::stepLine(params_.x0, params_.y0, params_.x1, params_.y1, grid_);
        break;
    case raster::Algorithm::DDA:
        raster::RasterEngine::ddaLine(params_.x0, params_.y0, params_.x1, params_.y1, grid_);
        break;
    case raster::Algorithm::BresenhamLine:
        raster::RasterEngine::bresenhamLine(params_.x0, params_.y0, params_.x1, params_.y1, grid_);
        break;
    case raster::Algorithm::BresenhamCircle:
        raster::RasterEngine::bresenhamCircle(params_.cx, params_.cy, params_.radius, grid_);
        break;
    case raster::Algorithm::Wu:
        raster::RasterEngine::wuLine(params_.x0, params_.y0, params_.x1, params_.y1, grid_);
        break;
    case raster::Algorithm::CastlePitewayLine:
        raster::RasterEngine::castlePitewayLine(params_.x0, params_.y0, params_.x1, params_.y1,
                                                grid_);
        break;
    case raster::Algorithm::CastlePitewayEllipse:
        raster::RasterEngine::conicEllipse(params_.cx, params_.cy, params_.rx, params_.ry, grid_);
        break;
    }
    const auto finish = std::chrono::steady_clock::now();
    lastMs_ = std::chrono::duration<double, std::milli>(finish - start).count();
    lastPixels_ = grid_.coveredPixels();
    emit gridChanged();
}

long long RasterController::lastPrimitivePixels() const {
    return lastPixels_;
}

QString RasterController::algorithmDescription() const {
    switch (algorithm_) {
    case raster::Algorithm::Step:
        return QStringLiteral(
            "<p><b>Пошаговый алгоритм.</b> Количество шагов N = max(|Δx|, |Δy|). "
            "На каждом шаге параметр t = i/N, координаты считаются по формулам "
            "<code>x = round(x₀ + Δx·t)</code>, <code>y = round(y₀ + Δy·t)</code>. "
            "Алгоритм простой, но использует деление и вещественные числа на каждом шаге.</p>");
    case raster::Algorithm::DDA:
        return QStringLiteral(
            "<p><b>Цифровой дифференциальный анализатор.</b> Шаги N = max(|Δx|, |Δy|), "
            "приращения xInc = Δx/N и yInc = Δy/N добавляются к текущим координатам. "
            "В отличие от пошагового алгоритма, здесь нет умножения на t на каждом шаге, "
            "зато ошибка округления накапливается. Оба метода используют вещественную арифметику "
            "и поэтому медленнее целочисленного Брезенхема.</p>");
    case raster::Algorithm::BresenhamLine:
        return QStringLiteral(
            "<p><b>Алгоритм Брезенхема для отрезка.</b> Обобщён на все восемь октантов: "
            "направления sx, sy выбираются по знакам Δx и Δy, а ошибка "
            "<code>e = |Δx| - |Δy|</code> обновляется только целочисленными сложениями. "
            "На каждом шаге выполняется один пиксель, поэтому отрезок получается 8-связным.</p>");
    case raster::Algorithm::BresenhamCircle:
        return QStringLiteral(
            "<p><b>Алгоритм Брезенхема для окружности.</b> Строится только одна восьмая часть "
            "окружности, остальные точки получаются отражениями относительно осей и диагоналей. "
            "Решение <code>d = 3 - 2r</code> показывает, какой пиксель ближе к окружности. "
            "Все вычисления целочисленные.</p>");
    case raster::Algorithm::Wu:
        return QStringLiteral(
            "<p><b>Сглаживание Ву.</b> Для каждого столбца находится точное пересечение y' "
            "с отрезком. Дробная часть f = y' - floor(y') задаёт интенсивности двух соседних "
            "пикселей: <code>I(нижний) = 1 - f</code>, <code>I(верхний) = f</code>. "
            "Сумма интенсивностей в столбце равна 1, поэтому линия выглядит гладкой.</p>");
    case raster::Algorithm::CastlePitewayLine:
        return QStringLiteral(
            "<p><b>Алгоритм Кастла-Питвея.</b> Строит код Ротштейна из букв S (шаг вдоль "
            "главной оси) и D (диагональный шаг), сближая нижнее и верхнее приближения "
            "медиантами. Все операции целочисленные. В первоисточнике (Castle, Pitteway, 1987) "
            "алгоритм предназначен для отрезков и даёт ту же растеризацию, что и Брезенхем.</p>");
    case raster::Algorithm::CastlePitewayEllipse:
        return QStringLiteral(
            "<p><b>Коническое сечение (эллипс/дуга).</b> Целочисленный алгоритм в духе "
            "Кастла-Питвея: ошибка <code>F(x,y) = b²x² + a²y² - a²b²</code> обновляется "
            "только сложениями, а точки отражаются в четыре квадранта. Формулировка 10А "
            "называет Кастла-Питвея алгоритмом кривых; здесь реализованы и классический "
            "отрезок, и целочисленное коническое сечение.</p>");
    }
    return QString();
}

QString RasterController::trace() const {
    const QString head = QStringLiteral("<h3>%1</h3>")
                             .arg(QString::fromUtf8(raster::algorithmTitle(algorithm_)));
    QString html = head + algorithmDescription();

    if (algorithm_ == raster::Algorithm::BresenhamCircle) {
        const int r = std::abs(params_.radius);
        html += QStringLiteral("<p>Центр (%1, %2), радиус %3. Начальное решение "
                               "<code>d = 3 - 2r = %4</code>.</p>")
                    .arg(params_.cx)
                    .arg(params_.cy)
                    .arg(r)
                    .arg(3 - 2 * r);
        html += tableHead({QStringLiteral("шаг"), QStringLiteral("x"), QStringLiteral("y"),
                           QStringLiteral("d"), QStringLiteral("8 точек")});
        int x = 0;
        int y = r;
        int d = 3 - 2 * r;
        int step = 0;
        while (x <= y && step < 12) {
            html += row({QString::number(step), QString::number(x), QString::number(y),
                         QString::number(d),
                         QStringLiteral("(%1,%2) и симметричные")
                             .arg(params_.cx + x)
                             .arg(params_.cy + y)});
            if (d < 0) {
                d += 4 * x + 6;
            } else {
                d += 4 * (x - y) + 10;
                --y;
            }
            ++x;
            ++step;
        }
        html += QStringLiteral("</table>");
        html += QStringLiteral("<p>После каждого шага к списку добавляются 8 симметричных точек: "
                               "(±x, ±y) и (±y, ±x).</p>");
        return html;
    }

    if (algorithm_ == raster::Algorithm::CastlePitewayEllipse) {
        html += QStringLiteral("<p>Центр (%1, %2), полуоси rx = %3, ry = %4.</p>")
                    .arg(params_.cx)
                    .arg(params_.cy)
                    .arg(params_.rx)
                    .arg(params_.ry);
        html += QStringLiteral("<p>Уравнение: <code>((x - cx)/rx)² + ((y - cy)/ry)² = 1</code>. "
                               "Алгоритм проходит первый квадрант, а остальные точки получает "
                               "отражениями. На каждом шаге меняется только ошибка, без умножений.</p>");
        html += QStringLiteral("<p><b>Проверка:</b> для точки на оси X: "
                               "<code>((cx + rx - cx)/rx)² + 0 = 1</code>; "
                               "для точки на оси Y аналогично.</p>");
        return html;
    }

    const int x0 = params_.x0;
    const int y0 = params_.y0;
    const int x1 = params_.x1;
    const int y1 = params_.y1;
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int steps = std::max(std::abs(dx), std::abs(dy));

    if (algorithm_ == raster::Algorithm::Step || algorithm_ == raster::Algorithm::DDA) {
        html += QStringLiteral("<p>Начало (%1, %2), конец (%3, %4), Δx = %5, Δy = %6, "
                               "N = max(|Δx|, |Δy|) = %7.</p>")
                    .arg(x0).arg(y0).arg(x1).arg(y1).arg(dx).arg(dy).arg(steps);
        if (algorithm_ == raster::Algorithm::Step) {
            html += QStringLiteral("<p><code>x(i) = round(x₀ + Δx·i/N)</code>, "
                                   "<code>y(i) = round(y₀ + Δy·i/N)</code>.</p>");
        } else {
            html += QStringLiteral("<p><code>xInc = Δx/N = %1</code>, "
                                   "<code>yInc = Δy/N = %2</code>.</p>")
                        .arg(steps ? static_cast<double>(dx) / steps : 0.0, 0, 'f', 4)
                        .arg(steps ? static_cast<double>(dy) / steps : 0.0, 0, 'f', 4);
        }
        html += tableHead({QStringLiteral("i"), QStringLiteral("t / накопление"),
                           QStringLiteral("x"), QStringLiteral("y")});
        const int show = std::min(steps + 1, 14);
        for (int i = 0; i < show; ++i) {
            double x = 0.0;
            double y = 0.0;
            QString tText;
            if (algorithm_ == raster::Algorithm::Step) {
                const double t = steps ? static_cast<double>(i) / steps : 0.0;
                x = x0 + dx * t;
                y = y0 + dy * t;
                tText = QString::number(t, 'f', 3);
            } else {
                x = x0 + (steps ? static_cast<double>(dx) / steps : 0.0) * i;
                y = y0 + (steps ? static_cast<double>(dy) / steps : 0.0) * i;
                tText = QStringLiteral("x=%1, y=%2").arg(x, 0, 'f', 2).arg(y, 0, 'f', 2);
            }
            html += row({QString::number(i), tText,
                         QString::number(static_cast<int>(std::lround(x))),
                         QString::number(static_cast<int>(std::lround(y)))});
        }
        html += QStringLiteral("</table>");
        if (steps + 1 > show) html += QStringLiteral("<p>… (показаны первые шаги)</p>");
        return html;
    }

    if (algorithm_ == raster::Algorithm::BresenhamLine) {
        html += QStringLiteral("<p>Δx = %1, Δy = %2. Обобщённый Брезенхем: "
                               "<code>sx = %3</code>, <code>sy = %4</code>, "
                               "<code>e₀ = |Δx| - |Δy| = %5</code>.</p>")
                    .arg(dx).arg(dy)
                    .arg(dx >= 0 ? 1 : -1)
                    .arg(dy >= 0 ? 1 : -1)
                    .arg(std::abs(dx) - std::abs(dy));
        html += tableHead({QStringLiteral("шаг"), QStringLiteral("пиксель"),
                           QStringLiteral("e"), QStringLiteral("e2")});
        int x = x0;
        int y = y0;
        int adx = std::abs(dx);
        int sx = (x0 < x1) ? 1 : -1;
        int ady = -std::abs(dy);
        int sy = (y0 < y1) ? 1 : -1;
        int error = adx + ady;
        int step = 0;
        while (step < 14) {
            html += row({QString::number(step),
                         QStringLiteral("(%1, %2)").arg(x).arg(y),
                         QString::number(error), QString::number(2 * error)});
            if (x == x1 && y == y1) break;
            const int twice = 2 * error;
            if (twice >= ady) { error += ady; x += sx; }
            if (twice <= adx) { error += adx; y += sy; }
            ++step;
        }
        html += QStringLiteral("</table>");
        return html;
    }

    if (algorithm_ == raster::Algorithm::Wu) {
        const bool steep = std::abs(dy) > std::abs(dx);
        int a0 = x0, b0 = y0, a1 = x1, b1 = y1;
        if (steep) {
            std::swap(a0, b0);
            std::swap(a1, b1);
        }
        if (a0 > a1) {
            std::swap(a0, a1);
            std::swap(b0, b1);
        }
        const int majorDx = a1 - a0;
        const double gradient = majorDx ? static_cast<double>(b1 - b0) / majorDx : 0.0;
        html += QStringLiteral("<p>Сглаживание Ву: f — дробная часть пересечения, "
                               "интенсивности двух соседних пикселей <code>1-f</code> и <code>f</code>. "
                               "Сумма в каждом столбце равна 1.</p>");
        html += tableHead({QStringLiteral("X"), QStringLiteral("y′"),
                           QStringLiteral("floor(y′)"), QStringLiteral("f"),
                           QStringLiteral("I нижн."), QStringLiteral("I верх.")});
        double intery = b0;
        const int show = std::min(majorDx + 1, 13);
        for (int i = 0; i < show; ++i) {
            const int base = static_cast<int>(std::floor(intery));
            const double f = intery - base;
            html += row({QString::number(a0 + i), QString::number(intery, 'f', 3),
                         QString::number(base), QString::number(f, 'f', 3),
                         QString::number(1.0 - f, 'f', 3), QString::number(f, 'f', 3)});
            intery += gradient;
        }
        html += QStringLiteral("</table>");
        html += QStringLiteral("<p>При <code>f = 0</code> верхний пиксель не закрашивается, "
                               "при <code>f = 1</code> — наоборот.</p>");
        return html;
    }

    // Кастл-Питвей для отрезка.
    const int adx = std::abs(dx);
    const int ady = std::abs(dy);
    const bool steep = ady > adx;
    const int major = steep ? ady : adx;
    const int minor = steep ? adx : ady;
    const std::vector<char> code = raster::RasterEngine::castlePitewayCode(major, minor);
    QString codeText;
    const int codeShow = std::min(static_cast<int>(code.size()), 60);
    for (int i = 0; i < codeShow; ++i) codeText += QLatin1Char(code[i]);
    if (static_cast<int>(code.size()) > codeShow) codeText += QStringLiteral("…");
    html += QStringLiteral("<p>Главная ось = %1, вторая = %2. Код Ротштейна: "
                           "<code>%3</code> (длина %4).</p>")
                .arg(major).arg(minor).arg(codeText).arg(static_cast<int>(code.size()));
    html += QStringLiteral("<p>Буква S — шаг на 1 вдоль главной оси, D — диагональный шаг "
                           "(+1 по главной и +1 по второй). Код строится сближением нижнего "
                           "и верхнего приближений: <code>m₁ = S</code>, <code>m₂ = D</code>; "
                           "если x &gt; y, то <code>m₂ = m₁ ⊕ ~m₂, x -= y</code>, иначе "
                           "<code>m₁ = m₂ ⊕ ~m₁, y -= x</code>.</p>");
    html += codePoints(code, x0, y0, (dx >= 0 ? 1 : -1), (dy >= 0 ? 1 : -1), steep);
    return html;
}

bool RasterController::benchmarkRunning() const {
    return watcher_ && watcher_->isRunning();
}

void RasterController::attachBenchmark(const QFuture<bench::Report>& future, const QString& title) {
    benchmarkTitle_ = title;
    watcher_->setFuture(future);
    progressTimer_->start();
    emit benchmarkStarted(title);
}

void RasterController::startStressBenchmark() {
    startFullBenchmark();
}

void RasterController::startFullBenchmark() {
    if (benchmarkRunning()) return;
    auto state = std::make_shared<ProgressState>();
    progressState_ = state;
    QFuture<bench::Report> future = QtConcurrent::run([state]() {
        bench::Report report = bench::runStress([state](int percent, const std::string& stage) {
            state->percent.store(percent * 45 / 100);
            std::lock_guard<std::mutex> lock(state->mutex);
            state->stage = stage;
        });
        const bench::Report charts = bench::runCharts([state](int percent, const std::string& stage) {
            state->percent.store(45 + percent * 55 / 100);
            std::lock_guard<std::mutex> lock(state->mutex);
            state->stage = stage;
        });
        report.lineCountSeries = charts.lineCountSeries;
        report.lineLengthSeries = charts.lineLengthSeries;
        report.circleCountSeries = charts.circleCountSeries;
        state->percent.store(100);
        return report;
    });
    attachBenchmark(future, QStringLiteral("Полный тест: 100 000 отрезков + 50 000 окружностей и графики"));
}

void RasterController::startChartsBenchmark() {
    if (benchmarkRunning()) return;
    auto state = std::make_shared<ProgressState>();
    progressState_ = state;
    QFuture<bench::Report> future = QtConcurrent::run([state]() {
        return bench::runCharts([state](int percent, const std::string& stage) {
            state->percent.store(percent);
            std::lock_guard<std::mutex> lock(state->mutex);
            state->stage = stage;
        });
    });
    attachBenchmark(future, QStringLiteral("Построение графиков зависимости времени"));
}

void RasterController::pollBenchmarkProgress() {
    if (!progressState_) return;
    int percent = progressState_->percent.load();
    std::string stage;
    {
        std::lock_guard<std::mutex> lock(progressState_->mutex);
        stage = progressState_->stage;
    }
    emit benchmarkProgress(percent, QString::fromStdString(stage));
}

void RasterController::handleBenchmarkFinished() {
    progressTimer_->stop();
    if (progressState_) {
        int percent = progressState_->percent.load();
        std::string stage;
        {
            std::lock_guard<std::mutex> lock(progressState_->mutex);
            stage = progressState_->stage;
        }
        emit benchmarkProgress(percent, QString::fromStdString(stage));
    }
    emit benchmarkFinished(watcher_->result());
}

void RasterController::cancelBenchmark() {
    if (watcher_ && watcher_->isRunning()) {
        watcher_->cancel();
    }
}
