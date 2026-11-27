#pragma once

#include "Benchmark.h"
#include "RasterEngine.h"
#include "VirtualGrid.h"

#include <QFutureWatcher>
#include <QObject>
#include <QString>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

class QTimer;

// ViewModel: хранит параметры, запускает алгоритмы в виртуальный растр
// и организует фоновый стресс-тест. Никакой отрисовки здесь нет.
class RasterController : public QObject {
    Q_OBJECT

public:
    struct Params {
        int x0 = -140;
        int y0 = -70;
        int x1 = 140;
        int y1 = 70;
        int cx = 0;
        int cy = 0;
        int radius = 70;
        int rx = 110;
        int ry = 65;
    };

    explicit RasterController(QObject* parent = nullptr);
    ~RasterController() override;

    const VirtualGrid& grid() const { return grid_; }
    const Params& params() const { return params_; }
    void setParams(const Params& params);

    raster::Algorithm algorithm() const { return algorithm_; }
    void setAlgorithm(raster::Algorithm algorithm);

    // Заполняет виртуальный растр и замеряет только время работы алгоритма.
    void draw();

    double lastMs() const { return lastMs_; }
    long long lastPixels() const { return lastPixels_; }
    long long lastPrimitivePixels() const;

    QString trace() const;
    QString algorithmDescription() const;

    bool benchmarkRunning() const;
    void startFullBenchmark();
    void startStressBenchmark();
    void startChartsBenchmark();
    void cancelBenchmark();

signals:
    void gridChanged();
    void benchmarkStarted(const QString& title);
    void benchmarkProgress(int percent, const QString& stage);
    void benchmarkFinished(const bench::Report& report);

private:
    struct ProgressState {
        std::atomic<int> percent{0};
        std::mutex mutex;
        std::string stage;
    };

    void attachBenchmark(const QFuture<bench::Report>& future, const QString& title);
    void handleBenchmarkFinished();
    void pollBenchmarkProgress();

    VirtualGrid grid_{321, 241};
    Params params_;
    raster::Algorithm algorithm_ = raster::Algorithm::BresenhamLine;
    double lastMs_ = 0.0;
    long long lastPixels_ = 0;

    QFutureWatcher<bench::Report>* watcher_ = nullptr;
    QTimer* progressTimer_ = nullptr;
    std::shared_ptr<ProgressState> progressState_;
    QString benchmarkTitle_;
};

Q_DECLARE_METATYPE(bench::Report)
