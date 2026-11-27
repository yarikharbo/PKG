#pragma once

#include "Benchmark.h"
#include "RasterController.h"

#include <QMainWindow>
#include <QPoint>
#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QTextBrowser;
class ChartWidget;
class RasterCanvas;

namespace scenes {
struct Scene;
}

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    // Служебные режимы для автоматической подготовки картинок и скриншотов.
    void exportDemoImages(const QString& directory);
    void exportTrace(const QString& file);
    void runSmoke(const QString& spec);
    void startBenchmarkForShot(const QString& file);
    void showInfoForShot(const QString& file);

private slots:
    void onAlgorithmChanged(int index);
    void onParamChanged();
    void drawCurrent();
    void onZoomChanged(int value);
    void onCanvasClicked(int x, int y);
    void onCanvasHovered(int x, int y);
    void loadSelectedScene();
    void savePicture();
    void showTrace();
    void showUserGuide();
    void startStressBenchmark();
    void startChartsBenchmark();
    void onBenchmarkStarted(const QString& title);
    void onBenchmarkProgress(int percent, const QString& stage);
    void onBenchmarkFinished(const bench::Report& report);
    void saveBenchmarkCsv();
    void saveReportHtml();

private:
    void buildUi();
    void buildToolBar();
    QWidget* buildRasterTab();
    QWidget* buildBenchmarkTab();
    void updateParameterVisibility();
    void updateMarkers();
    void updateStats();
    void leaveSceneMode();
    RasterController::Params currentParams() const;
    void applyParams();
    void setSpinValue(QSpinBox* box, int value);

    void fillBenchmarkTable(const bench::Report& report);
    void updateCharts(const bench::Report& report);
    QString buildReportHtml() const;
    QString benchmarkHtml() const;
    QString userGuideHtml() const;

    RasterController controller_;
    QTabWidget* tabs_ = nullptr;
    RasterCanvas* canvas_ = nullptr;
    QScrollArea* canvasScroll_ = nullptr;

    QComboBox* algorithmBox_ = nullptr;
    QWidget* lineGroup_ = nullptr;
    QWidget* circleGroup_ = nullptr;
    QWidget* ellipseGroup_ = nullptr;
    QSpinBox* x0Box_ = nullptr;
    QSpinBox* y0Box_ = nullptr;
    QSpinBox* x1Box_ = nullptr;
    QSpinBox* y1Box_ = nullptr;
    QSpinBox* cxBox_ = nullptr;
    QSpinBox* cyBox_ = nullptr;
    QSpinBox* radiusBox_ = nullptr;
    QSpinBox* rxBox_ = nullptr;
    QSpinBox* ryBox_ = nullptr;

    QSlider* zoomSlider_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QCheckBox* pixelBorderBox_ = nullptr;
    QCheckBox* coordGridBox_ = nullptr;
    QCheckBox* axesBox_ = nullptr;
    QCheckBox* labelsBox_ = nullptr;
    QLabel* statsLabel_ = nullptr;
    QLabel* hintLabel_ = nullptr;

    QComboBox* sceneBox_ = nullptr;
    std::shared_ptr<scenes::Scene> scene_;
    VirtualGrid galleryGrid_{321, 241};
    bool sceneMode_ = false;

    QTableWidget* benchmarkTable_ = nullptr;
    ChartWidget* lineCountChart_ = nullptr;
    ChartWidget* lineLengthChart_ = nullptr;
    ChartWidget* circleCountChart_ = nullptr;
    QTextBrowser* benchmarkNotes_ = nullptr;
    QProgressBar* benchmarkProgress_ = nullptr;
    QLabel* benchmarkStatus_ = nullptr;
    QPushButton* stressButton_ = nullptr;
    QPushButton* chartsButton_ = nullptr;

    bench::Report lastReport_;
    bool hasReport_ = false;
    bool updating_ = false;
    int clickCount_ = 0;
    QPoint clickStart_;

    QString pendingBenchmarkShot_;
    QString pendingInfoShot_;
};
