#include "MainWindow.h"

#include "ChartWidget.h"
#include "DemoScenes.h"
#include "RasterCanvas.h"
#include "RasterEngine.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMap>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTextStream>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

QString titleOf(raster::Algorithm algorithm) {
    return QString::fromUtf8(raster::algorithmTitle(algorithm));
}

QString idOf(raster::Algorithm algorithm) {
    return QString::fromUtf8(raster::algorithmId(algorithm));
}

QString cellText(long long value) {
    return QString::number(value);
}

QString msText(double value) {
    if (value >= 100.0) return QString::number(value, 'f', 1);
    if (value >= 1.0) return QString::number(value, 'f', 3);
    return QString::number(value, 'f', 4);
}

QString htmlTableRow(const QStringList& cells, const QString& style = QString()) {
    QString html = QStringLiteral("<tr");
    if (!style.isEmpty()) html += QStringLiteral(" style='%1'").arg(style);
    html += QStringLiteral(">");
    for (const QString& cell : cells) {
        html += QStringLiteral("<td style='padding:4px 9px;border:1px solid #d8e0e8;'>") + cell +
                QStringLiteral("</td>");
    }
    html += QStringLiteral("</tr>");
    return html;
}

const bench::Timing* findTiming(const std::vector<bench::Timing>& list, const QString& part) {
    for (const bench::Timing& timing : list) {
        if (QString::fromStdString(timing.algorithm).contains(part)) return &timing;
    }
    return nullptr;
}

QString reportStyle() {
    return QStringLiteral(
        "<style>"
        "body{font-family:'Segoe UI',Arial,sans-serif;font-size:10.5pt;line-height:1.45;"
        "color:#22313f;margin:18px;}"
        "h1{font-size:18pt;color:#123a5c;margin-bottom:4px;}"
        "h2{font-size:13.5pt;color:#145a86;border-bottom:2px solid #d7e5ef;padding-bottom:3px;"
        "margin-top:22px;}"
        "h3{font-size:11.5pt;color:#1b5e20;margin-top:16px;}"
        "code{background:#eef4f8;padding:1px 4px;border-radius:3px;}"
        "table{border-collapse:collapse;margin:8px 0 12px 0;}"
        "th{background:#e7f0f7;padding:5px 9px;border:1px solid #cfdce6;}"
        ".note{background:#fff8e1;border-left:4px solid #f9a825;padding:8px 12px;margin:10px 0;}"
        ".ok{color:#1b5e20;font-weight:bold;}"
        "ul{margin-top:4px;}"
        "</style>");
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    buildUi();
    buildToolBar();
    setWindowTitle(QStringLiteral("Лабораторная работа 4 — Базовые растровые алгоритмы (группа 10А)"));
    resize(1460, 930);
    statusBar()->showMessage(QStringLiteral("Готово"));

    controller_.setAlgorithm(static_cast<raster::Algorithm>(algorithmBox_->currentData().toInt()));
    applyParams();
    updateParameterVisibility();
    drawCurrent();
}

void MainWindow::buildToolBar() {
    auto* toolbar = addToolBar(QStringLiteral("main"));
    toolbar->setMovable(false);

    auto* infoButton = new QPushButton(QStringLiteral("i"), toolbar);
    infoButton->setFixedSize(30, 30);
    infoButton->setToolTip(QStringLiteral("Как пользоваться приложением"));
    infoButton->setStyleSheet(QStringLiteral(
        "QPushButton{font-weight:bold;font-size:15px;border:1px solid #8095a8;border-radius:15px;}"));
    connect(infoButton, &QPushButton::clicked, this, &MainWindow::showUserGuide);
    toolbar->addWidget(infoButton);

    auto* saveButton = new QPushButton(QStringLiteral("Сохранить PNG…"), toolbar);
    connect(saveButton, &QPushButton::clicked, this, &MainWindow::savePicture);
    toolbar->addWidget(saveButton);

    auto* reportButton = new QPushButton(QStringLiteral("Сохранить отчёт…"), toolbar);
    connect(reportButton, &QPushButton::clicked, this, &MainWindow::saveReportHtml);
    toolbar->addWidget(reportButton);

    toolbar->addSeparator();
    auto* title = new QLabel(QStringLiteral("  Виртуальный растр • 4 базовых алгоритма • Ву • Кастл-Питвей"), toolbar);
    toolbar->addWidget(title);
}

void MainWindow::buildUi() {
    tabs_ = new QTabWidget(this);
    tabs_->addTab(buildRasterTab(), QStringLiteral("Растр"));
    tabs_->addTab(buildBenchmarkTab(), QStringLiteral("Бенчмарк"));
    setCentralWidget(tabs_);
}

QWidget* MainWindow::buildRasterTab() {
    auto* tab = new QWidget(this);
    auto* row = new QHBoxLayout(tab);
    row->setContentsMargins(8, 8, 8, 8);
    row->setSpacing(10);

    auto* panel = new QWidget(tab);
    panel->setFixedWidth(365);
    auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(2, 2, 2, 2);
    column->setSpacing(8);

    auto* algorithmGroup = new QGroupBox(QStringLiteral("Алгоритм"), panel);
    auto* algorithmLayout = new QVBoxLayout(algorithmGroup);
    algorithmBox_ = new QComboBox(algorithmGroup);
    const raster::Algorithm algorithms[] = {
        raster::Algorithm::Step,
        raster::Algorithm::DDA,
        raster::Algorithm::BresenhamLine,
        raster::Algorithm::BresenhamCircle,
        raster::Algorithm::Wu,
        raster::Algorithm::CastlePitewayLine,
        raster::Algorithm::CastlePitewayEllipse,
    };
    for (raster::Algorithm algorithm : algorithms) {
        algorithmBox_->addItem(titleOf(algorithm), static_cast<int>(algorithm));
    }
    algorithmBox_->setCurrentIndex(2); // Брезенхем, отрезок
    algorithmLayout->addWidget(algorithmBox_);
    column->addWidget(algorithmGroup);

    lineGroup_ = new QGroupBox(QStringLiteral("Отрезок: (x₀, y₀) → (x₁, y₁)"), panel);
    auto* lineLayout = new QGridLayout(lineGroup_);
    auto makeSpin = [](QWidget* parent, int minimum, int maximum, int value) {
        auto* spin = new QSpinBox(parent);
        spin->setRange(minimum, maximum);
        spin->setValue(value);
        spin->setMinimumWidth(76);
        return spin;
    };
    const RasterController::Params defaults;
    x0Box_ = makeSpin(lineGroup_, -160, 160, defaults.x0);
    y0Box_ = makeSpin(lineGroup_, -120, 120, defaults.y0);
    x1Box_ = makeSpin(lineGroup_, -160, 160, defaults.x1);
    y1Box_ = makeSpin(lineGroup_, -120, 120, defaults.y1);
    lineLayout->addWidget(new QLabel(QStringLiteral("x₀"), lineGroup_), 0, 0);
    lineLayout->addWidget(x0Box_, 0, 1);
    lineLayout->addWidget(new QLabel(QStringLiteral("y₀"), lineGroup_), 0, 2);
    lineLayout->addWidget(y0Box_, 0, 3);
    lineLayout->addWidget(new QLabel(QStringLiteral("x₁"), lineGroup_), 1, 0);
    lineLayout->addWidget(x1Box_, 1, 1);
    lineLayout->addWidget(new QLabel(QStringLiteral("y₁"), lineGroup_), 1, 2);
    lineLayout->addWidget(y1Box_, 1, 3);
    column->addWidget(lineGroup_);

    circleGroup_ = new QGroupBox(QStringLiteral("Окружность: центр и радиус"), panel);
    auto* circleLayout = new QGridLayout(circleGroup_);
    cxBox_ = makeSpin(circleGroup_, -160, 160, defaults.cx);
    cyBox_ = makeSpin(circleGroup_, -120, 120, defaults.cy);
    radiusBox_ = makeSpin(circleGroup_, 1, 120, defaults.radius);
    circleLayout->addWidget(new QLabel(QStringLiteral("cx"), circleGroup_), 0, 0);
    circleLayout->addWidget(cxBox_, 0, 1);
    circleLayout->addWidget(new QLabel(QStringLiteral("cy"), circleGroup_), 0, 2);
    circleLayout->addWidget(cyBox_, 0, 3);
    circleLayout->addWidget(new QLabel(QStringLiteral("R"), circleGroup_), 1, 0);
    circleLayout->addWidget(radiusBox_, 1, 1);
    column->addWidget(circleGroup_);

    ellipseGroup_ = new QGroupBox(QStringLiteral("Эллипс: центр и полуоси"), panel);
    auto* ellipseLayout = new QGridLayout(ellipseGroup_);
    rxBox_ = makeSpin(ellipseGroup_, 1, 160, defaults.rx);
    ryBox_ = makeSpin(ellipseGroup_, 1, 120, defaults.ry);
    ellipseLayout->addWidget(new QLabel(QStringLiteral("rx"), ellipseGroup_), 0, 0);
    ellipseLayout->addWidget(rxBox_, 0, 1);
    ellipseLayout->addWidget(new QLabel(QStringLiteral("ry"), ellipseGroup_), 0, 2);
    ellipseLayout->addWidget(ryBox_, 0, 3);
    column->addWidget(ellipseGroup_);

    auto* actionRow = new QHBoxLayout();
    auto* drawButton = new QPushButton(QStringLiteral("Построить"), panel);
    drawButton->setDefault(true);
    auto* traceButton = new QPushButton(QStringLiteral("Показать расчёт"), panel);
    actionRow->addWidget(drawButton);
    actionRow->addWidget(traceButton);
    column->addLayout(actionRow);

    auto* viewGroup = new QGroupBox(QStringLiteral("Отображение"), panel);
    auto* viewLayout = new QVBoxLayout(viewGroup);
    auto* zoomRow = new QHBoxLayout();
    zoomRow->addWidget(new QLabel(QStringLiteral("Масштаб:"), viewGroup));
    zoomSlider_ = new QSlider(Qt::Horizontal, viewGroup);
    zoomSlider_->setRange(1, 24);
    zoomSlider_->setValue(3);
    zoomLabel_ = new QLabel(QStringLiteral("3 px"), viewGroup);
    zoomLabel_->setMinimumWidth(48);
    zoomRow->addWidget(zoomSlider_, 1);
    zoomRow->addWidget(zoomLabel_);
    viewLayout->addLayout(zoomRow);

    auto* checks = new QGridLayout();
    pixelBorderBox_ = new QCheckBox(QStringLiteral("Границы пикселей"), viewGroup);
    coordGridBox_ = new QCheckBox(QStringLiteral("Сетка координат"), viewGroup);
    axesBox_ = new QCheckBox(QStringLiteral("Оси X/Y"), viewGroup);
    labelsBox_ = new QCheckBox(QStringLiteral("Подписи"), viewGroup);
    pixelBorderBox_->setChecked(true);
    coordGridBox_->setChecked(true);
    axesBox_->setChecked(true);
    labelsBox_->setChecked(true);
    checks->addWidget(pixelBorderBox_, 0, 0);
    checks->addWidget(coordGridBox_, 0, 1);
    checks->addWidget(axesBox_, 1, 0);
    checks->addWidget(labelsBox_, 1, 1);
    viewLayout->addLayout(checks);
    column->addWidget(viewGroup);

    auto* sceneGroup = new QGroupBox(QStringLiteral("Демонстрационные картинки"), panel);
    auto* sceneLayout = new QVBoxLayout(sceneGroup);
    sceneBox_ = new QComboBox(sceneGroup);
    for (const std::string& id : scenes::ids()) {
        sceneBox_->addItem(QString::fromUtf8(scenes::title(id).c_str()),
                           QString::fromStdString(id));
    }
    sceneLayout->addWidget(sceneBox_);
    auto* sceneButtons = new QHBoxLayout();
    auto* loadSceneButton = new QPushButton(QStringLiteral("Загрузить сцену"), sceneGroup);
    auto* saveSceneButton = new QPushButton(QStringLiteral("Сохранить PNG…"), sceneGroup);
    sceneButtons->addWidget(loadSceneButton);
    sceneButtons->addWidget(saveSceneButton);
    sceneLayout->addLayout(sceneButtons);
    column->addWidget(sceneGroup);

    statsLabel_ = new QLabel(panel);
    statsLabel_->setTextFormat(Qt::RichText);
    statsLabel_->setWordWrap(true);
    statsLabel_->setText(QStringLiteral("Постройте линию, окружность или эллипс."));
    column->addWidget(statsLabel_);

    hintLabel_ = new QLabel(
        QStringLiteral("Координата (x, y) — центр квадратного пикселя. Оси проходят через центры "
                       "пикселей, линии сетки — через целые координаты. ЛКМ: первый щелчок — точка A, "
                       "второй — точка B. Для окружности/эллипса: центр, затем радиус/полуоси."),
        panel);
    hintLabel_->setWordWrap(true);
    column->addWidget(hintLabel_);
    column->addStretch(1);

    row->addWidget(panel);

    canvas_ = new RasterCanvas(tab);
    canvas_->setGrid(&controller_.grid());
    canvasScroll_ = new QScrollArea(tab);
    canvasScroll_->setWidgetResizable(false);
    canvasScroll_->setAlignment(Qt::AlignCenter);
    canvasScroll_->setWidget(canvas_);
    row->addWidget(canvasScroll_, 1);

    connect(algorithmBox_, &QComboBox::currentIndexChanged, this, &MainWindow::onAlgorithmChanged);
    for (QSpinBox* spin : {x0Box_, y0Box_, x1Box_, y1Box_, cxBox_, cyBox_, radiusBox_, rxBox_, ryBox_}) {
        connect(spin, &QSpinBox::valueChanged, this, &MainWindow::onParamChanged);
    }
    connect(drawButton, &QPushButton::clicked, this, &MainWindow::drawCurrent);
    connect(traceButton, &QPushButton::clicked, this, &MainWindow::showTrace);
    connect(zoomSlider_, &QSlider::valueChanged, this, &MainWindow::onZoomChanged);
    connect(pixelBorderBox_, &QCheckBox::toggled, canvas_, &RasterCanvas::setShowPixelBorders);
    connect(coordGridBox_, &QCheckBox::toggled, canvas_, &RasterCanvas::setShowCoordinateGrid);
    connect(axesBox_, &QCheckBox::toggled, canvas_, &RasterCanvas::setShowAxes);
    connect(labelsBox_, &QCheckBox::toggled, canvas_, &RasterCanvas::setShowLabels);
    connect(canvas_, &RasterCanvas::cellClicked, this, &MainWindow::onCanvasClicked);
    connect(canvas_, &RasterCanvas::hovered, this, &MainWindow::onCanvasHovered);
    connect(loadSceneButton, &QPushButton::clicked, this, &MainWindow::loadSelectedScene);
    connect(saveSceneButton, &QPushButton::clicked, this, &MainWindow::savePicture);
    connect(&controller_, &RasterController::gridChanged, canvas_, [this]() { canvas_->update(); });

    return tab;
}

QWidget* MainWindow::buildBenchmarkTab() {
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(8, 8, 8, 8);

    auto* top = new QHBoxLayout();
    stressButton_ = new QPushButton(QStringLiteral("Полный тест (100 000 + 50 000 + графики)"), tab);
    chartsButton_ = new QPushButton(QStringLiteral("Построить графики"), tab);
    auto* csvButton = new QPushButton(QStringLiteral("Сохранить CSV…"), tab);
    top->addWidget(stressButton_);
    top->addWidget(chartsButton_);
    top->addWidget(csvButton);
    benchmarkProgress_ = new QProgressBar(tab);
    benchmarkProgress_->setRange(0, 100);
    benchmarkProgress_->setValue(0);
    benchmarkProgress_->setMinimumWidth(230);
    top->addWidget(benchmarkProgress_, 1);
    layout->addLayout(top);

    benchmarkStatus_ = new QLabel(QStringLiteral("Готов к запуску. Замеряется только заполнение виртуального растра, без интерфейса."), tab);
    benchmarkStatus_->setWordWrap(true);
    layout->addWidget(benchmarkStatus_);

    benchmarkTable_ = new QTableWidget(tab);
    benchmarkTable_->setColumnCount(6);
    benchmarkTable_->setHorizontalHeaderLabels(
        {QStringLiteral("Алгоритм"), QStringLiteral("Тип"), QStringLiteral("Примитивов"),
         QStringLiteral("Время, мс"), QStringLiteral("мкс/примитив"), QStringLiteral("Пикселей")});
    benchmarkTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    benchmarkTable_->verticalHeader()->setVisible(false);
    benchmarkTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    benchmarkTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    benchmarkTable_->setMaximumHeight(185);
    layout->addWidget(benchmarkTable_);

    auto* charts = new QGridLayout();
    lineCountChart_ = new ChartWidget(tab);
    lineLengthChart_ = new ChartWidget(tab);
    circleCountChart_ = new ChartWidget(tab);
    benchmarkNotes_ = new QTextBrowser(tab);
    benchmarkNotes_->setOpenExternalLinks(true);
    benchmarkNotes_->setStyleSheet(QStringLiteral("QTextBrowser{background:#ffffff;color:#22313f;}"));
    benchmarkNotes_->setHtml(QStringLiteral("<p>Здесь появятся выводы по замерам.</p>"));
    charts->addWidget(lineCountChart_, 0, 0);
    charts->addWidget(lineLengthChart_, 0, 1);
    charts->addWidget(circleCountChart_, 1, 0);
    charts->addWidget(benchmarkNotes_, 1, 1);
    layout->addLayout(charts, 1);

    lineCountChart_->setSeries({}, QStringLiteral("Время от количества отрезков"),
                              QStringLiteral("Количество отрезков"), QStringLiteral("Время, мс"));
    lineLengthChart_->setSeries({}, QStringLiteral("Время от длины линии"),
                               QStringLiteral("Длина, пикселей"), QStringLiteral("мкс на отрезок"));
    circleCountChart_->setSeries({}, QStringLiteral("Время от количества окружностей"),
                                QStringLiteral("Количество окружностей"), QStringLiteral("Время, мс"));

    connect(stressButton_, &QPushButton::clicked, this, &MainWindow::startStressBenchmark);
    connect(chartsButton_, &QPushButton::clicked, this, &MainWindow::startChartsBenchmark);
    connect(csvButton, &QPushButton::clicked, this, &MainWindow::saveBenchmarkCsv);
    connect(&controller_, &RasterController::benchmarkStarted, this, &MainWindow::onBenchmarkStarted);
    connect(&controller_, &RasterController::benchmarkProgress, this, &MainWindow::onBenchmarkProgress);
    connect(&controller_, &RasterController::benchmarkFinished, this, &MainWindow::onBenchmarkFinished);
    return tab;
}

void MainWindow::updateParameterVisibility() {
    const auto algorithm = static_cast<raster::Algorithm>(algorithmBox_->currentData().toInt());
    const bool line = algorithm == raster::Algorithm::Step || algorithm == raster::Algorithm::DDA ||
                      algorithm == raster::Algorithm::BresenhamLine || algorithm == raster::Algorithm::Wu ||
                      algorithm == raster::Algorithm::CastlePitewayLine;
    lineGroup_->setVisible(line);
    circleGroup_->setVisible(algorithm == raster::Algorithm::BresenhamCircle);
    ellipseGroup_->setVisible(algorithm == raster::Algorithm::CastlePitewayEllipse);
}

void MainWindow::onAlgorithmChanged(int index) {
    Q_UNUSED(index);
    if (updating_) return;
    const auto algorithm = static_cast<raster::Algorithm>(algorithmBox_->currentData().toInt());
    controller_.setAlgorithm(algorithm);
    updateParameterVisibility();
    leaveSceneMode();
    drawCurrent();
}

void MainWindow::onParamChanged() {
    if (updating_) return;
    drawCurrent();
}

void MainWindow::setSpinValue(QSpinBox* box, int value) {
    if (!box) return;
    QSignalBlocker blocker(box);
    box->setValue(value);
}

RasterController::Params MainWindow::currentParams() const {
    RasterController::Params params;
    params.x0 = x0Box_->value();
    params.y0 = y0Box_->value();
    params.x1 = x1Box_->value();
    params.y1 = y1Box_->value();
    params.cx = cxBox_->value();
    params.cy = cyBox_->value();
    params.radius = radiusBox_->value();
    params.rx = rxBox_->value();
    params.ry = ryBox_->value();
    return params;
}

void MainWindow::applyParams() {
    controller_.setParams(currentParams());
}

void MainWindow::drawCurrent() {
    if (sceneMode_) leaveSceneMode();
    applyParams();
    controller_.draw();
    canvas_->setGrid(&controller_.grid());
    updateMarkers();
    updateStats();
    statusBar()->showMessage(QStringLiteral("Построено: %1").arg(titleOf(controller_.algorithm())), 2500);
}

void MainWindow::updateMarkers() {
    if (sceneMode_) {
        canvas_->setMarkers(false, QPoint(), QPoint());
        return;
    }
    const RasterController::Params params = currentParams();
    const auto algorithm = controller_.algorithm();
    QPoint a;
    QPoint b;
    switch (algorithm) {
    case raster::Algorithm::Step:
    case raster::Algorithm::DDA:
    case raster::Algorithm::BresenhamLine:
    case raster::Algorithm::Wu:
    case raster::Algorithm::CastlePitewayLine:
        a = QPoint(params.x0, params.y0);
        b = QPoint(params.x1, params.y1);
        break;
    case raster::Algorithm::BresenhamCircle:
        a = QPoint(params.cx, params.cy);
        b = QPoint(params.cx + params.radius, params.cy);
        break;
    case raster::Algorithm::CastlePitewayEllipse:
        a = QPoint(params.cx, params.cy);
        b = QPoint(params.cx + params.rx, params.cy);
        break;
    }
    canvas_->setMarkers(true, a, b);
}

void MainWindow::updateStats() {
    if (sceneMode_ && scene_) {
        long long unique = 0;
        for (int y = -scene_->height / 2; y <= scene_->height / 2; ++y) {
            for (int x = -scene_->width / 2; x <= scene_->width / 2; ++x) {
                bool covered = false;
                for (const scenes::SceneLayer& layer : scene_->layers) {
                    if (layer.grid.pixel(x, y) > 0.0f) {
                        covered = true;
                        break;
                    }
                }
                if (covered) ++unique;
            }
        }
        statsLabel_->setText(
            QStringLiteral("<b>Демо-сцена:</b> %1<br><b>Закрашенных пикселей:</b> %2")
                .arg(QString::fromStdString(scene_->title))
                .arg(unique));
        return;
    }
    statsLabel_->setText(
        QStringLiteral("<b>Время:</b> %1 мс (%2 мкс)<br><b>Пикселей:</b> %3")
            .arg(QString::number(controller_.lastMs(), 'f', 4))
            .arg(QString::number(controller_.lastMs() * 1000.0, 'f', 2))
            .arg(controller_.lastPixels()));
}

void MainWindow::onZoomChanged(int value) {
    zoomLabel_->setText(QStringLiteral("%1 px").arg(value));
    canvas_->setCellSize(value);
}

void MainWindow::onCanvasHovered(int x, int y) {
    statusBar()->showMessage(QStringLiteral("Курсор: пиксель (%1, %2) — его центр имеет координаты (%1, %2)").arg(x).arg(y));
}

void MainWindow::onCanvasClicked(int x, int y) {
    if (sceneMode_) return;
    const auto algorithm = controller_.algorithm();
    const bool lineAlgorithm = algorithm == raster::Algorithm::Step || algorithm == raster::Algorithm::DDA ||
                               algorithm == raster::Algorithm::BresenhamLine || algorithm == raster::Algorithm::Wu ||
                               algorithm == raster::Algorithm::CastlePitewayLine;

    if (clickCount_ == 0) {
        clickStart_ = QPoint(x, y);
        clickCount_ = 1;
        if (lineAlgorithm) {
            setSpinValue(x0Box_, x);
            setSpinValue(y0Box_, y);
            statusBar()->showMessage(QStringLiteral("Точка A: (%1, %2). Щёлкните точку B.").arg(x).arg(y));
        } else if (algorithm == raster::Algorithm::BresenhamCircle) {
            setSpinValue(cxBox_, x);
            setSpinValue(cyBox_, y);
            statusBar()->showMessage(QStringLiteral("Центр: (%1, %2). Щёлкните точку на радиусе.").arg(x).arg(y));
        } else {
            setSpinValue(cxBox_, x);
            setSpinValue(cyBox_, y);
            statusBar()->showMessage(QStringLiteral("Центр: (%1, %2). Щёлкните точку на полуосях.").arg(x).arg(y));
        }
        applyParams();
        updateMarkers();
        return;
    }

    clickCount_ = 0;
    if (lineAlgorithm) {
        setSpinValue(x1Box_, x);
        setSpinValue(y1Box_, y);
    } else if (algorithm == raster::Algorithm::BresenhamCircle) {
        const int radius = std::max(1, std::max(std::abs(x - clickStart_.x()), std::abs(y - clickStart_.y())));
        setSpinValue(radiusBox_, radius);
    } else {
        const int rx = std::max(1, std::abs(x - clickStart_.x()));
        const int ry = std::max(1, std::abs(y - clickStart_.y()));
        setSpinValue(rxBox_, rx);
        setSpinValue(ryBox_, ry);
    }
    drawCurrent();
}

void MainWindow::leaveSceneMode() {
    if (!sceneMode_) return;
    sceneMode_ = false;
    scene_.reset();
    canvas_->setGrid(&controller_.grid());
    updating_ = true;
    pixelBorderBox_->setChecked(true);
    coordGridBox_->setChecked(true);
    axesBox_->setChecked(true);
    labelsBox_->setChecked(true);
    updating_ = false;
    canvas_->setShowPixelBorders(true);
    canvas_->setShowCoordinateGrid(true);
    canvas_->setShowAxes(true);
    canvas_->setShowLabels(true);
}

void MainWindow::loadSelectedScene() {
    const QString id = sceneBox_->currentData().toString();
    scene_ = std::make_shared<scenes::Scene>(scenes::build(id.toStdString()));
    sceneMode_ = true;
    canvas_->setScene(scene_.get());
    updating_ = true;
    pixelBorderBox_->setChecked(false);
    coordGridBox_->setChecked(false);
    axesBox_->setChecked(false);
    labelsBox_->setChecked(false);
    updating_ = false;
    canvas_->setShowPixelBorders(false);
    canvas_->setShowCoordinateGrid(false);
    canvas_->setShowAxes(false);
    canvas_->setShowLabels(false);
    zoomSlider_->setValue(4);
    updateStats();
    tabs_->setCurrentIndex(0);
    statusBar()->showMessage(QStringLiteral("Загружена демонстрационная картинка: %1")
                                 .arg(QString::fromStdString(scene_->title)), 4000);
}

void MainWindow::savePicture() {
    QString suggested;
    if (sceneMode_ && scene_) {
        suggested = QStringLiteral("scene_%1.png").arg(QString::fromStdString(scene_->id));
    } else {
        suggested = QStringLiteral("raster_%1.png").arg(idOf(controller_.algorithm()));
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить изображение"), QDir::current().filePath(suggested),
        QStringLiteral("PNG (*.png);;Все файлы (*.*)"));
    if (path.isEmpty()) return;

    const QImage image = sceneMode_
                             ? canvas_->renderPicture(4, false, false)
                             : canvas_->renderPicture(zoomSlider_->value(), coordGridBox_->isChecked(),
                                                      axesBox_->isChecked());
    if (image.save(path)) {
        statusBar()->showMessage(QStringLiteral("Сохранено: %1").arg(path), 4000);
    } else {
        QMessageBox::warning(this, QStringLiteral("Ошибка"), QStringLiteral("Не удалось сохранить файл."));
    }
}

void MainWindow::showTrace() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Пошаговый расчёт — %1").arg(titleOf(controller_.algorithm())));
    dialog.resize(820, 680);
    auto* layout = new QVBoxLayout(&dialog);
    auto* browser = new QTextBrowser(&dialog);
    browser->setStyleSheet(QStringLiteral("QTextBrowser{background:#ffffff;color:#22313f;}"));
    browser->setHtml(controller_.trace());
    layout->addWidget(browser, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::showUserGuide() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Как пользоваться приложением"));
    dialog.resize(860, 680);
    auto* layout = new QVBoxLayout(&dialog);
    auto* browser = new QTextBrowser(&dialog);
    browser->setStyleSheet(QStringLiteral("QTextBrowser{background:#ffffff;color:#22313f;}"));
    browser->setHtml(userGuideHtml());
    layout->addWidget(browser, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::startStressBenchmark() {
    tabs_->setCurrentIndex(1);
    controller_.startStressBenchmark();
}

void MainWindow::startChartsBenchmark() {
    tabs_->setCurrentIndex(1);
    controller_.startChartsBenchmark();
}

void MainWindow::onBenchmarkStarted(const QString& title) {
    stressButton_->setEnabled(false);
    chartsButton_->setEnabled(false);
    benchmarkProgress_->setValue(0);
    benchmarkStatus_->setText(title + QStringLiteral(" — идёт замер…"));
}

void MainWindow::onBenchmarkProgress(int percent, const QString& stage) {
    benchmarkProgress_->setValue(std::clamp(percent, 0, 100));
    if (!stage.isEmpty()) benchmarkStatus_->setText(stage);
}

void MainWindow::onBenchmarkFinished(const bench::Report& report) {
    lastReport_ = report;
    hasReport_ = true;
    stressButton_->setEnabled(true);
    chartsButton_->setEnabled(true);
    benchmarkProgress_->setValue(100);
    benchmarkStatus_->setText(QStringLiteral("Готово. Замеры выполнены для чистого виртуального растра."));
    fillBenchmarkTable(report);
    updateCharts(report);
    benchmarkNotes_->setHtml(benchmarkHtml());

    if (!pendingBenchmarkShot_.isEmpty()) {
        const QString path = pendingBenchmarkShot_;
        pendingBenchmarkShot_.clear();
        QTimer::singleShot(700, this, [this, path]() {
            grab().save(path);
            QApplication::quit();
        });
    }
}

void MainWindow::fillBenchmarkTable(const bench::Report& report) {
    benchmarkTable_->setRowCount(0);
    auto addRow = [this](const bench::Timing& timing, const QString& type) {
        const int row = benchmarkTable_->rowCount();
        benchmarkTable_->insertRow(row);
        const double usPerPrimitive =
            timing.primitives > 0 ? timing.ms * 1000.0 / timing.primitives : 0.0;
        benchmarkTable_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(timing.algorithm)));
        benchmarkTable_->setItem(row, 1, new QTableWidgetItem(type));
        benchmarkTable_->setItem(row, 2, new QTableWidgetItem(cellText(timing.primitives)));
        benchmarkTable_->setItem(row, 3, new QTableWidgetItem(msText(timing.ms)));
        benchmarkTable_->setItem(row, 4, new QTableWidgetItem(QString::number(usPerPrimitive, 'f', 3)));
        benchmarkTable_->setItem(row, 5, new QTableWidgetItem(cellText(timing.pixels)));
    };
    for (const bench::Timing& timing : report.lineStress) addRow(timing, QStringLiteral("отрезки"));
    for (const bench::Timing& timing : report.circleStress) addRow(timing, QStringLiteral("окружности"));
}

void MainWindow::updateCharts(const bench::Report& report) {
    lineCountChart_->setSeries(report.lineCountSeries, QStringLiteral("Время от количества отрезков"),
                               QStringLiteral("Количество отрезков"), QStringLiteral("Время, мс"));
    lineLengthChart_->setSeries(report.lineLengthSeries, QStringLiteral("Время от длины линии"),
                                QStringLiteral("Длина, пикселей"), QStringLiteral("мкс на отрезок"));
    circleCountChart_->setSeries(report.circleCountSeries, QStringLiteral("Время от количества окружностей"),
                                 QStringLiteral("Количество окружностей"), QStringLiteral("Время, мс"));
}

void MainWindow::saveBenchmarkCsv() {
    if (!hasReport_) {
        QMessageBox::information(this, QStringLiteral("Бенчмарк"), QStringLiteral("Сначала выполните замеры."));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить результаты"), QDir::current().filePath(QStringLiteral("benchmark.csv")),
        QStringLiteral("CSV (*.csv);;Все файлы (*.*)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка"), QStringLiteral("Не удалось открыть файл."));
        return;
    }
    QTextStream stream(&file);
    stream << QChar(0xFEFF);
    stream << "algorithm;type;primitives;total_ms;us_per_primitive;pixels\n";
    auto writeTiming = [&stream](const bench::Timing& timing, const char* type) {
        const double usPerPrimitive = timing.primitives > 0 ? timing.ms * 1000.0 / timing.primitives : 0.0;
        stream << QString::fromStdString(timing.algorithm) << ';' << type << ';'
               << timing.primitives << ';' << QString::number(timing.ms, 'f', 4) << ';'
               << QString::number(usPerPrimitive, 'f', 4) << ';' << timing.pixels << '\n';
    };
    for (const bench::Timing& timing : lastReport_.lineStress) writeTiming(timing, "line");
    for (const bench::Timing& timing : lastReport_.circleStress) writeTiming(timing, "circle");
    stream << "\nseries;x;y\n";
    auto writeSeries = [&stream](const std::vector<bench::Series>& list, const char* name) {
        for (const bench::Series& series : list) {
            for (const auto& point : series.points) {
                stream << name << ';' << series.title.c_str() << ';' << point.first << ';'
                       << QString::number(point.second, 'f', 4) << '\n';
            }
        }
    };
    writeSeries(lastReport_.lineCountSeries, "count");
    writeSeries(lastReport_.lineLengthSeries, "length");
    writeSeries(lastReport_.circleCountSeries, "circle_count");
    file.close();
    statusBar()->showMessage(QStringLiteral("CSV сохранён: %1").arg(path), 4000);
}

void MainWindow::saveReportHtml() {
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить отчёт"), QDir::current().filePath(QStringLiteral("otchet_lr4.html")),
        QStringLiteral("HTML (*.html);;Все файлы (*.*)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка"), QStringLiteral("Не удалось открыть файл."));
        return;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << buildReportHtml();
    file.close();
    statusBar()->showMessage(QStringLiteral("Отчёт сохранён: %1").arg(path), 4000);
}

QString MainWindow::benchmarkHtml() const {
    if (!hasReport_) {
        return QStringLiteral("<p>Бенчмарк ещё не запускался. Нажмите «Полный стресс-тест» или "
                              "«Построить графики» на вкладке «Бенчмарк».</p>");
    }
    QString html;
    auto timingTable = [](const std::vector<bench::Timing>& list, const QString& title) {
        QString table = QStringLiteral("<h3>%1</h3>").arg(title);
        if (list.empty()) {
            table += QStringLiteral("<p>Нет данных: в этом запуске строились только графики.</p>");
            return table;
        }
        table += QStringLiteral("<table><tr><th>Алгоритм</th><th>Примитивов</th>"
                                "<th>Время, мс</th><th>мкс/примитив</th><th>Пикселей</th></tr>");
        for (const bench::Timing& timing : list) {
            const double us = timing.primitives > 0 ? timing.ms * 1000.0 / timing.primitives : 0.0;
            table += htmlTableRow({QString::fromStdString(timing.algorithm), QString::number(timing.primitives),
                                   msText(timing.ms), QString::number(us, 'f', 3),
                                   QString::number(timing.pixels)});
        }
        table += QStringLiteral("</table>");
        return table;
    };

    html += timingTable(lastReport_.lineStress, QStringLiteral("Стресс-тест: 100 000 отрезков"));
    html += timingTable(lastReport_.circleStress, QStringLiteral("Стресс-тест: 50 000 окружностей"));

    const bench::Timing* dda = findTiming(lastReport_.lineStress, QStringLiteral("ЦДА"));
    const bench::Timing* bres = findTiming(lastReport_.lineStress, QStringLiteral("Брезенхем: отрезок"));
    const bench::Timing* step = findTiming(lastReport_.lineStress, QStringLiteral("Пошаговый"));
    const bench::Timing* wu = findTiming(lastReport_.lineStress, QStringLiteral("Ву"));
    if (dda && bres && bres->ms > 0.0) {
        const double ratio = dda->ms / bres->ms;
        html += QStringLiteral(
                    "<div class='note'><b>Почему ЦДА медленнее Брезенхема.</b> "
                    "ЦДА на каждом пикселе выполняет сложение вещественных чисел, округление "
                    "<code>lround</code> и хранит координаты в <code>double</code>. Брезенхем "
                    "обходится целочисленным сложением и одним сравнением, без делений и округлений. "
                    "В замере ЦДА: %1 мс, Брезенхем: %2 мс, отношение %3×. "
                    "Пошаговый алгоритм дополнительно умножает Δx·t на каждом шаге: %4 мс. "
                    "Ву рисует два пикселя на столбец и считает дробную часть: %5 мс.</div>")
                    .arg(msText(dda->ms), msText(bres->ms), QString::number(ratio, 'f', 2),
                         step ? msText(step->ms) : QStringLiteral("—"),
                         wu ? msText(wu->ms) : QStringLiteral("—"));
    }

    html += QStringLiteral(
        "<p><b>Методика.</b> Использовался <code>std::chrono::steady_clock</code>; "
        "интерфейс во время замера не работает. Виртуальный растр 801×601, "
        "100 000 случайных отрезков образуют веер: все выходят из окрестности центра "
        "в случайных направлениях (все 8 октантов), длина 12…260; плюс 50 000 окружностей "
        "радиусом 1…110. Для каждого алгоритма бралось лучшее из трёх повторений, чтобы "
        "уменьшить влияние планировщика ОС.</p>");
    html += QStringLiteral(
        "<p>Графики на вкладке «Бенчмарк» показывают линейный рост времени от количества "
        "примитивов и рост времени на один отрезок от его длины. Это подтверждает, что "
        "стоимость алгоритма пропорциональна числу закрашиваемых пикселей, а не количеству "
        "примитивов само по себе.</p>");
    return html;
}

QString MainWindow::buildReportHtml() const {
    QString html = QStringLiteral("<!DOCTYPE html><html><head><meta charset='utf-8'>");
    html += reportStyle();
    html += QStringLiteral("</head><body>");
    html += QStringLiteral(
        "<h1>Лабораторная работа № 4</h1>"
        "<p><b>Базовые растровые алгоритмы.</b> Вариант с дополнительными заданиями и условиями "
        "группы 10А: виртуальный растр, обобщённые алгоритмы для всех 8 октантов, бенчмарк "
        "100 000 отрезков + 50 000 окружностей, сглаживание Ву и целочисленный Кастл-Питвей.</p>");

    html += QStringLiteral(
        "<h2>1. Что реализовано</h2><ul>"
        "<li>Пошаговый алгоритм, ЦДА, Брезенхем для отрезка, Брезенхем для окружности.</li>"
        "<li>Сглаживание Ву с честным расчётом прозрачности двух соседних пикселей.</li>"
        "<li>Кастл-Питвей для отрезка (код Ротштейна) и целочисленное коническое сечение "
        "(эллипс/дуга) в духе того же подхода.</li>"
        "<li>Виртуальный растр <code>VirtualGrid</code>: алгоритмы только заполняют матрицу чисел, "
        "а <code>RasterCanvas</code> (GridPainter) рисует её после.</li>"
        "<li>Стресс-тест и графики зависимости времени от количества примитивов и длины линий.</li>"
        "<li>Цветные демонстрационные картинки: домик, часы, солнышко, кораблик.</li>"
        "</ul>");

    html += QStringLiteral(
        "<h2>2. Архитектура</h2>"
        "<ul>"
        "<li><b>RasterEngine</b> — статические методы, принимают только целые координаты и "
        "<code>IRasterTarget</code> с единственным методом <code>setPixel(x, y, intensity)</code>. "
        "Внутри нет ни Qt, ни QPainter, ни QImage.</li>"
        "<li><b>VirtualGrid</b> — двумерный массив <code>float</code> (закрашенность 0…1), "
        "начало координат в центре, ось Y вверх.</li>"
        "<li><b>RasterCanvas (GridPainter)</b> — компонент UI, который рисует увеличенные квадраты "
        "пикселей, сетку, оси и подписи на основе готового массива.</li>"
        "<li><b>RasterController</b> — ViewModel: параметры, запуск алгоритма, замер времени, "
        "фоновый бенчмарк.</li>"
        "</ul>");

    html += QStringLiteral(
        "<h2>3. Привязка целых координат к дискретной сетке</h2>"
        "<p>Пиксель — это квадрат размером 1×1. Пиксель с целочисленными координатами "
        "<code>(x, y)</code> имеет центр ровно в точке <code>(x, y)</code>, а его границы "
        "проходят по полуцелым координатам <code>x−0.5</code>, <code>x+0.5</code>, "
        "<code>y−0.5</code>, <code>y+0.5</code>. Поэтому линия из (0,0) в (8,3) проходит "
        "через центры восьми-девяти пикселей, а не между ними.</p>"
        "<p>Начало координат (0,0) расположено в центре поля. Ось Y направлена вверх, поэтому "
        "строка массива вычисляется как <code>row = height/2 − y</code>, а столбец как "
        "<code>column = width/2 + x</code>. Оси X и Y проходят через центры центрального столбца "
        "и центральной строки. Сетка координат рисуется через целые значения, подписи стоят на "
        "осях. При масштабе 1 пиксель = 1 экранный пиксель, при масштабе 8 — квадрат 8×8.</p>");

    html += QStringLiteral(
        "<h2>4. Базовые алгоритмы и сопроводительные вычисления</h2>"
        "<h3>4.1. Пошаговый алгоритм: (0,0) → (8,3)</h3>"
        "<p>Δx = 8, Δy = 3, N = max(8,3) = 8. На каждом шаге "
        "<code>x = round(0 + 8·i/8) = i</code>, <code>y = round(0 + 3·i/8)</code>.</p>"
        "<table><tr><th>i</th><th>0</th><th>1</th><th>2</th><th>3</th><th>4</th><th>5</th><th>6</th><th>7</th><th>8</th></tr>"
        "<tr><td>t</td><td>0</td><td>0.125</td><td>0.25</td><td>0.375</td><td>0.5</td><td>0.625</td><td>0.75</td><td>0.875</td><td>1</td></tr>"
        "<tr><td>y′</td><td>0</td><td>0.375</td><td>0.75</td><td>1.125</td><td>1.5</td><td>1.875</td><td>2.25</td><td>2.625</td><td>3</td></tr>"
        "<tr><td>round(y′)</td><td>0</td><td>0</td><td>1</td><td>1</td><td>2</td><td>2</td><td>2</td><td>3</td><td>3</td></tr></table>"
        "<p>Пиксели: (0,0), (1,0), (2,1), (3,1), (4,2), (5,2), (6,2), (7,3), (8,3).</p>");

    html += QStringLiteral(
        "<h3>4.2. ЦДА: (0,0) → (8,3)</h3>"
        "<p>N = 8, xInc = 8/8 = 1, yInc = 3/8 = 0.375. Координаты накапливаются сложением: "
        "<code>y ← y + 0.375</code>, затем округляются.</p>"
        "<table><tr><th>i</th><th>0</th><th>1</th><th>2</th><th>3</th><th>4</th><th>5</th><th>6</th><th>7</th><th>8</th></tr>"
        "<tr><td>x</td><td>0</td><td>1</td><td>2</td><td>3</td><td>4</td><td>5</td><td>6</td><td>7</td><td>8</td></tr>"
        "<tr><td>y до округления</td><td>0</td><td>0.375</td><td>0.75</td><td>1.125</td><td>1.5</td><td>1.875</td><td>2.25</td><td>2.625</td><td>3</td></tr>"
        "<tr><td>round(y)</td><td>0</td><td>0</td><td>1</td><td>1</td><td>2</td><td>2</td><td>2</td><td>3</td><td>3</td></tr></table>"
        "<p>Результат совпадает с пошаговым алгоритмом, но деление выполняется один раз, "
        "а затем используются сложения. Ошибка округления при этом накапливается.</p>");

    html += QStringLiteral(
        "<h3>4.3. Брезенхем: (0,0) → (8,3)</h3>"
        "<p>dx = 8, dy = −3, e₀ = dx + dy = 5. На каждом шаге <code>e2 = 2e</code>; "
        "если <code>e2 ≥ dy</code>, идём по X; если <code>e2 ≤ dx</code>, идём по Y.</p>"
        "<table><tr><th>шаг</th><th>пиксель</th><th>e до шага</th><th>e2</th><th>действие</th></tr>"
        "<tr><td>0</td><td>(0,0)</td><td>5</td><td>10</td><td>X</td></tr>"
        "<tr><td>1</td><td>(1,0)</td><td>2</td><td>4</td><td>X, Y</td></tr>"
        "<tr><td>2</td><td>(2,1)</td><td>7</td><td>14</td><td>X</td></tr>"
        "<tr><td>3</td><td>(3,1)</td><td>4</td><td>8</td><td>X, Y</td></tr>"
        "<tr><td>4</td><td>(4,2)</td><td>9</td><td>18</td><td>X</td></tr>"
        "<tr><td>5</td><td>(5,2)</td><td>6</td><td>12</td><td>X</td></tr>"
        "<tr><td>6</td><td>(6,2)</td><td>3</td><td>6</td><td>X, Y</td></tr>"
        "<tr><td>7</td><td>(7,3)</td><td>8</td><td>16</td><td>X</td></tr>"
        "<tr><td>8</td><td>(8,3)</td><td>5</td><td>—</td><td>конец</td></tr></table>"
        "<p>Алгоритм обобщён: знаки dx и dy задают направления sx, sy, поэтому он работает "
        "во всех восьми октантах, а не только в первом.</p>");

    html += QStringLiteral(
        "<h3>4.4. Брезенхем для окружности: R = 5</h3>"
        "<p>Начальное решение <code>d = 3 − 2R = −7</code>, x = 0, y = 5. "
        "Строится одна восьмая, остальные точки получаются отражениями.</p>"
        "<table><tr><th>шаг</th><th>x</th><th>y</th><th>d</th><th>действие</th></tr>"
        "<tr><td>0</td><td>0</td><td>5</td><td>−7</td><td>d &lt; 0: d += 4x+6</td></tr>"
        "<tr><td>1</td><td>1</td><td>5</td><td>−1</td><td>d &lt; 0: d += 4x+6</td></tr>"
        "<tr><td>2</td><td>2</td><td>5</td><td>9</td><td>d ≥ 0: d += 4(x−y)+10, y−−</td></tr>"
        "<tr><td>3</td><td>3</td><td>4</td><td>7</td><td>d ≥ 0: y−−</td></tr>"
        "<tr><td>4</td><td>4</td><td>3</td><td>13</td><td>d ≥ 0: y−−</td></tr>"
        "<tr><td>5</td><td>5</td><td>2</td><td>27</td><td>x &gt; y — стоп</td></tr></table>"
        "<p>Восемь симметричных точек каждого шага: (±x, ±y) и (±y, ±x) относительно центра. "
        "Для R = 5 получаются, например, (0,5), (3,4), (4,3), (5,0) и их отражения.</p>");

    html += QStringLiteral(
        "<h3>4.5. Сглаживание Ву: (0,0) → (8,3)</h3>"
        "<p>Градиент = Δy/Δx = 3/8 = 0.375. Для каждого столбца X находится точное y′, "
        "f = y′ − floor(y′). Нижний пиксель получает интенсивность 1−f, верхний — f.</p>"
        "<table><tr><th>X</th><th>y′</th><th>floor(y′)</th><th>f</th><th>I нижн.</th><th>I верх.</th></tr>"
        "<tr><td>0</td><td>0</td><td>0</td><td>0</td><td>1</td><td>0</td></tr>"
        "<tr><td>1</td><td>0.375</td><td>0</td><td>0.375</td><td>0.625</td><td>0.375</td></tr>"
        "<tr><td>2</td><td>0.75</td><td>0</td><td>0.75</td><td>0.25</td><td>0.75</td></tr>"
        "<tr><td>3</td><td>1.125</td><td>1</td><td>0.125</td><td>0.875</td><td>0.125</td></tr>"
        "<tr><td>4</td><td>1.5</td><td>1</td><td>0.5</td><td>0.5</td><td>0.5</td></tr>"
        "<tr><td>5</td><td>1.875</td><td>1</td><td>0.875</td><td>0.125</td><td>0.875</td></tr>"
        "<tr><td>6</td><td>2.25</td><td>2</td><td>0.25</td><td>0.75</td><td>0.25</td></tr>"
        "<tr><td>7</td><td>2.625</td><td>2</td><td>0.625</td><td>0.375</td><td>0.625</td></tr>"
        "<tr><td>8</td><td>3</td><td>3</td><td>0</td><td>1</td><td>0</td></tr></table>"
        "<p>Сумма интенсивностей в каждом столбце равна 1. Именно поэтому линия Ву выглядит "
        "гладкой, а не ступенчатой.</p>");

    html += QStringLiteral(
        "<h3>4.6. Кастл-Питвей: (0,0) → (11,5)</h3>"
        "<p>Начальные приближения: m₁ = S, m₂ = D, x = 11−5 = 6, y = 5. "
        "Правила: если x &gt; y, то <code>m₂ = m₁ ⊕ ~m₂, x −= y</code>; "
        "если x &lt; y, то <code>m₁ = m₂ ⊕ ~m₁, y −= x</code>; при x = y результат "
        "<code>(m₂ ⊕ ~m₁)</code> повторяется x раз.</p>"
        "<pre>x=6, y=5: x>y -> m2=SD, x=1\n"
        "x=1, y=5: x<y -> m1=SDS, y=4\n"
        "x=1, y=4: m1=SDSDS, y=3\n"
        "x=1, y=3: m1=SDSDSDS, y=2\n"
        "x=1, y=2: m1=SDSDSDSDS, y=1\n"
        "x=y=1: результат = SD ⊕ ~(SDSDSDSDS) = SDSDSDSDSDS</pre>"
        "<p>Код <code>SDSDSDSDSDS</code> содержит 6 шагов S и 5 шагов D и даёт ту же "
        "растеризацию, что и Брезенхем. В исходной статье Кастла-Питвея алгоритм предназначен "
        "для отрезков; в работе также реализовано целочисленное коническое сечение (эллипс), "
        "чтобы выполнить формулировку 10А о кривых.</p>"
        "<h3>4.7. Коническое сечение (эллипс)</h3>"
        "<p>Для эллипса с полуосями rx, ry проверяется уравнение "
        "<code>((x−cx)/rx)² + ((y−cy)/ry)² = 1</code>. Ошибка обновляется только сложениями, "
        "а точки отражаются в четыре квадранта. При rx = ry получается окружность; алгоритм "
        "корректно работает и при rx ≠ ry, и при малых полуосях.</p>");

    html += QStringLiteral(
        "<h2>5. Временные характеристики</h2>");
    html += benchmarkHtml();

    html += QStringLiteral(
        "<h2>6. Условия группы 10А</h2><ul>"
        "<li><span class='ok'>✔</span> Полный запрет на рисование примитивов внутри алгоритмов: "
        "они принимают <code>IRasterTarget</code> и только заполняют числовой массив.</li>"
        "<li><span class='ok'>✔</span> <code>VirtualGrid</code> — двумерная матрица закрашенности; "
        "сетка и пиксели рисуются после работы алгоритма.</li>"
        "<li><span class='ok'>✔</span> Бенчмарк: веер из 100 000 отрезков во всех 8 октантах и "
        "50 000 окружностей разного радиуса; время измеряется <code>std::chrono::steady_clock</code> "
        "без учёта UI; строятся графики от количества и длины.</li>"
        "<li><span class='ok'>✔</span> Брезенхем для линии и окружности обобщён на все 8 октантов "
        "и 8-кратную симметрию.</li>"
        "<li><span class='ok'>✔</span> Ву: честная дробная часть координаты задаёт alpha двух "
        "соседних пикселей; сумма интенсивностей равна 1.</li>"
        "<li><span class='ok'>✔</span> Кастл-Питвей: целочисленный код Ротштейна; дополнительно "
        "целочисленное коническое сечение.</li>"
        "<li><span class='ok'>✔</span> Дружелюбный интерфейс: масштаб, сетка, оси, подписи, "
        "подсказки, кнопка «i», демонстрационные картинки, сохранение PNG, пошаговый расчёт.</li>"
        "</ul>");

    html += QStringLiteral(
        "<h2>7. Сборка и запуск</h2>"
        "<p>Qt 6 (MinGW 64-bit), CMake + Ninja:</p>"
        "<pre>cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=E:/Qt/6.11.0/mingw_64 -S . -B build\n"
        "cmake --build build\n"
        "./build/Lab4RasterAlgorithms.exe</pre>"
        "<p>Готовый exe и минимальный набор DLL находятся в папке <code>deploy</code>. "
        "Приложение работает без установленного Qt, если рядом лежат Qt6Core/Gui/Widgets/Concurrent, "
        "рантайм MinGW, <code>platforms/qwindows.dll</code> и <code>styles/qmodernwindowsstyle.dll</code>.</p>");

    html += QStringLiteral(
        "<h2>8. Обозначения на экране</h2>"
        "<p><b>A</b> и <b>B</b> — концы отрезка; для окружности A — центр, B — точка на радиусе; "
        "для эллипса B — точка на полуосях. <b>X</b> — красная ось абсцисс, <b>Y</b> — зелёная ось "
        "ординат. Подписи сетки — целые координаты центров пикселей. В режиме Ву полупрозрачные "
        "клетки на краях линии показывают вычисленную интенсивность.</p>");

    html += QStringLiteral("</body></html>");
    return html;
}

QString MainWindow::userGuideHtml() const {
    return QStringLiteral(
        "<html><head><meta charset='utf-8'>"
        "<style>body{font-family:'Segoe UI',Arial,sans-serif;font-size:10.5pt;color:#22313f;"
        "line-height:1.45;margin:14px;}h2{color:#145a86;font-size:13pt;border-bottom:1px solid #d7e5ef;}"
        "h3{color:#2e5d34;font-size:11pt;margin-bottom:2px;}code{background:#eef4f8;padding:1px 4px;}"
        "li{margin-bottom:3px;}</style></head><body>"
        "<h1>Как пользоваться приложением</h1>"
        "<p>Это приложение иллюстрирует базовые растровые алгоритмы. Все линии, окружности и "
        "эллипсы сначала строятся в виртуальном массиве, и только потом выводятся на экран "
        "крупными квадратными пикселями.</p>"

        "<h2>1. Выбор алгоритма</h2>"
        "<p>В левой панели вкладки <b>«Растр»</b> выберите алгоритм в списке:</p>"
        "<ul><li>Пошаговый алгоритм, ЦДА, Брезенхем (отрезок), Брезенхем (окружность);</li>"
        "<li>Ву — сглаженная линия;</li>"
        "<li>Кастл-Питвей (отрезок) — целочисленный код Ротштейна;</li>"
        "<li>Кастл-Питвей (эллипс) — целочисленное коническое сечение.</li></ul>"

        "<h2>2. Ввод координат</h2>"
        "<p>Для отрезка задайте x₀, y₀, x₁, y₁. Для окружности — cx, cy и радиус R. "
        "Для эллипса — cx, cy и полуоси rx, ry. Координаты можно вводить в поля или "
        "щелкать мышью по полю:</p>"
        "<ul><li>первый щелчок задаёт точку A (для окружности/эллипса — центр);</li>"
        "<li>второй щелчок задаёт точку B (радиус или полуоси);</li>"
        "<li>после этого можно снова щёлкать — цикл повторяется.</li></ul>"
        "<p>Кнопка <b>«Построить»</b> перерисовывает фигуру. Кнопка <b>«Показать расчёт»</b> "
        "открывает пошаговую таблицу вычислений для текущего алгоритма и координат.</p>"

        "<h2>3. Сетка, оси и координаты</h2>"
        "<p>Каждый пиксель — квадрат 1×1. Целая координата (x, y) — это центр пикселя, "
        "а границы проходят по полуцелым значениям. Ось X красная, ось Y зелёная; "
        "они проходят через центры центральной строки и столбца. Подписи сетки — целые "
        "координаты. Масштаб задаёт размер одного пикселя на экране: от 1 до 24 экранных "
        "пикселей. Флажки позволяют включать и выключать границы пикселей, сетку, оси и подписи.</p>"
        "<p>Строка состояния внизу показывает координату пикселя под курсором.</p>"

        "<h2>4. Сглаживание Ву</h2>"
        "<p>Выберите «Ву: сглаженная линия». На краях линии появятся полупрозрачные пиксели: "
        "их яркость — это вычисленная интенсивность. В пошаговом расчёте видно, как дробная "
        "часть f задаёт интенсивности 1−f и f, а их сумма равна 1.</p>"

        "<h2>5. Демонстрационные картинки</h2>"
        "<p>В группе «Демонстрационные картинки» выберите домик, часы, солнышко или кораблик "
        "и нажмите «Загрузить сцену». Это не абстрактные фигуры, а цветные сцены, построенные "
        "теми же растровыми алгоритмами. Кнопка «Сохранить PNG…» сохраняет картинку без сетки "
        "и подписей в высоком разрешении.</p>"

        "<h2>6. Бенчмарк</h2>"
        "<p>Вкладка <b>«Бенчмарк»</b> содержит два режима:</p>"
        "<ul><li><b>Полный стресс-тест</b> — веер из 100 000 случайных отрезков во всех "
        "8 октантах и 50 000 окружностей. Показывает суммарное время каждого алгоритма.</li>"
        "<li><b>Построить графики</b> — зависимость времени от количества примитивов и от длины "
        "линии. Графики помогают увидеть, что время растёт линейно.</li></ul>"
        "<p>Замеры выполняются в фоне, только для заполнения виртуального массива, без "
        "интерфейса. Результаты можно сохранить в CSV.</p>"

        "<h2>7. Сохранение</h2>"
        "<p>Кнопка <b>«Сохранить PNG…»</b> на панели инструментов сохраняет текущее поле "
        "(с сеткой и осями для алгоритмов или чистую картинку для сцены). Кнопка "
        "<b>«Сохранить отчёт…»</b> сохраняет полный HTML-отчёт с формулами, примерами и "
        "результатами бенчмарка.</p>"

        "<h2>8. Горячие подсказки</h2>"
        "<ul><li>Если фигура не видна, проверьте, что координаты входят в диапазон "
        "x = −160…160, y = −120…120.</li>"
        "<li>Для очень маленького радиуса включите масштаб 8–16, чтобы увидеть отдельные "
        "пиксели.</li>"
        "<li>Кнопка <b>i</b> на панели инструментов всегда открывает это руководство.</li></ul>"
        "</body></html>");
}

void MainWindow::exportTrace(const QString& file) {
    QString html = QStringLiteral("<html><head><meta charset='utf-8'></head><body>");
    for (int i = 0; i < algorithmBox_->count(); ++i) {
        controller_.setAlgorithm(static_cast<raster::Algorithm>(algorithmBox_->itemData(i).toInt()));
        html += controller_.trace();
    }
    html += QStringLiteral("</body></html>");
    QFile out(file);
    if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream stream(&out);
        stream.setEncoding(QStringConverter::Utf8);
        stream << html;
    }
}

void MainWindow::exportDemoImages(const QString& directory) {
    QDir dir(directory);
    dir.mkpath(QStringLiteral("."));

    // 1. Цветные сцены.
    for (const std::string& id : scenes::ids()) {
        scenes::Scene scene = scenes::build(id);
        canvas_->setScene(&scene);
        const QImage image = canvas_->renderPicture(4, false, false);
        image.save(dir.filePath(QStringLiteral("scene_%1.png").arg(QString::fromStdString(id))));
    }

    // 2. Галереи алгоритмов: по 8 лучей во всех октантах или семейство кривых.
    auto saveGallery = [&](raster::Algorithm algorithm, const QString& name) {
        galleryGrid_.clear();
        if (algorithm == raster::Algorithm::BresenhamCircle) {
            for (int radius : {18, 36, 54, 72, 90, 108}) {
                raster::RasterEngine::bresenhamCircle(0, 0, radius, galleryGrid_);
            }
        } else if (algorithm == raster::Algorithm::CastlePitewayEllipse) {
            const int radii[][2] = {{140, 40}, {120, 70}, {90, 90}, {70, 110}};
            for (const auto& pair : radii) {
                raster::RasterEngine::conicEllipse(0, 0, pair[0], pair[1], galleryGrid_);
            }
        } else {
            static const double degrees[] = {12.0, 33.0, 58.0, 81.0, 103.0, 127.0, 149.0, 172.0,
                                             191.0, 214.0, 237.0, 259.0, 281.0, 304.0, 327.0, 349.0};
            for (double degree : degrees) {
                const double angle = degree * 3.14159265358979323846 / 180.0;
                const int x = static_cast<int>(std::lround(120.0 * std::cos(angle)));
                const int y = static_cast<int>(std::lround(120.0 * std::sin(angle)));
                switch (algorithm) {
                case raster::Algorithm::Step:
                    raster::RasterEngine::stepLine(0, 0, x, y, galleryGrid_);
                    break;
                case raster::Algorithm::DDA:
                    raster::RasterEngine::ddaLine(0, 0, x, y, galleryGrid_);
                    break;
                case raster::Algorithm::BresenhamLine:
                    raster::RasterEngine::bresenhamLine(0, 0, x, y, galleryGrid_);
                    break;
                case raster::Algorithm::Wu:
                    raster::RasterEngine::wuLine(0, 0, x, y, galleryGrid_);
                    break;
                case raster::Algorithm::CastlePitewayLine:
                    raster::RasterEngine::castlePitewayLine(0, 0, x, y, galleryGrid_);
                    break;
                default:
                    break;
                }
            }
        }
        canvas_->setGrid(&galleryGrid_);
        const QImage image = canvas_->renderPicture(4, true, true);
        image.save(dir.filePath(QStringLiteral("algo_%1.png").arg(name)));
    };

    saveGallery(raster::Algorithm::BresenhamLine, QStringLiteral("bresenham_line"));
    saveGallery(raster::Algorithm::Step, QStringLiteral("step"));
    saveGallery(raster::Algorithm::DDA, QStringLiteral("dda"));
    saveGallery(raster::Algorithm::Wu, QStringLiteral("wu"));
    saveGallery(raster::Algorithm::CastlePitewayLine, QStringLiteral("castle_line"));
    saveGallery(raster::Algorithm::BresenhamCircle, QStringLiteral("bresenham_circle"));
    saveGallery(raster::Algorithm::CastlePitewayEllipse, QStringLiteral("castle_ellipse"));

    // 3. Крупный пример сглаживания: видно отдельные пиксели и их прозрачность.
    galleryGrid_.clear();
    static const double closeDegrees[] = {15.0, 50.0, 75.0, 110.0, 140.0, 170.0, 200.0, 230.0,
                                          260.0, 290.0, 320.0, 350.0};
    for (double degree : closeDegrees) {
        const double angle = degree * 3.14159265358979323846 / 180.0;
        const int x = static_cast<int>(std::lround(40.0 * std::cos(angle)));
        const int y = static_cast<int>(std::lround(40.0 * std::sin(angle)));
        raster::RasterEngine::wuLine(0, 0, x, y, galleryGrid_);
    }
    canvas_->setGrid(&galleryGrid_);
    canvas_->renderPicture(10, false, true).save(dir.filePath(QStringLiteral("wu_closeup.png")));

    canvas_->setGrid(&controller_.grid());
}

void MainWindow::runSmoke(const QString& spec) {
    QMap<QString, QString> values;
    for (const QString& part : spec.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QStringList pair = part.split(QLatin1Char('='));
        if (pair.size() >= 2) values.insert(pair[0].trimmed(), pair.mid(1).join(QLatin1Char('=')).trimmed());
    }
    if (values.contains(QStringLiteral("scene"))) {
        const QString id = values.value(QStringLiteral("scene"));
        const int index = sceneBox_->findData(id);
        if (index >= 0) {
            sceneBox_->setCurrentIndex(index);
            loadSelectedScene();
        }
    }
    if (values.contains(QStringLiteral("algo"))) {
        const QString id = values.value(QStringLiteral("algo"));
        for (int i = 0; i < algorithmBox_->count(); ++i) {
            if (idOf(static_cast<raster::Algorithm>(algorithmBox_->itemData(i).toInt())) == id) {
                algorithmBox_->setCurrentIndex(i);
                break;
            }
        }
        setSpinValue(x0Box_, values.value(QStringLiteral("x0"), QString::number(x0Box_->value())).toInt());
        setSpinValue(y0Box_, values.value(QStringLiteral("y0"), QString::number(y0Box_->value())).toInt());
        setSpinValue(x1Box_, values.value(QStringLiteral("x1"), QString::number(x1Box_->value())).toInt());
        setSpinValue(y1Box_, values.value(QStringLiteral("y1"), QString::number(y1Box_->value())).toInt());
        setSpinValue(cxBox_, values.value(QStringLiteral("cx"), QString::number(cxBox_->value())).toInt());
        setSpinValue(cyBox_, values.value(QStringLiteral("cy"), QString::number(cyBox_->value())).toInt());
        setSpinValue(radiusBox_, values.value(QStringLiteral("r"), QString::number(radiusBox_->value())).toInt());
        setSpinValue(rxBox_, values.value(QStringLiteral("rx"), QString::number(rxBox_->value())).toInt());
        setSpinValue(ryBox_, values.value(QStringLiteral("ry"), QString::number(ryBox_->value())).toInt());
        drawCurrent();
    }
    if (values.contains(QStringLiteral("file"))) {
        const QString path = values.value(QStringLiteral("file"));
        const QImage image = sceneMode_ ? canvas_->renderPicture(4, false, false)
                                        : canvas_->renderPicture(4, true, true);
        image.save(path);
    }
    if (values.contains(QStringLiteral("tab"))) {
        const QString tab = values.value(QStringLiteral("tab"));
        if (tab == QStringLiteral("bench")) tabs_->setCurrentIndex(1);
        else tabs_->setCurrentIndex(0);
    }
}

void MainWindow::startBenchmarkForShot(const QString& file) {
    pendingBenchmarkShot_ = file;
    tabs_->setCurrentIndex(1);
    controller_.startFullBenchmark();
}

void MainWindow::showInfoForShot(const QString& file) {
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QStringLiteral("Как пользоваться приложением"));
    dialog->resize(860, 680);
    auto* layout = new QVBoxLayout(dialog);
    auto* browser = new QTextBrowser(dialog);
    browser->setStyleSheet(QStringLiteral("QTextBrowser{background:#ffffff;color:#22313f;}"));
    browser->setHtml(userGuideHtml());
    layout->addWidget(browser, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog->show();
    QTimer::singleShot(500, dialog, [dialog, file]() {
        dialog->grab().save(file);
        QApplication::quit();
    });
}

