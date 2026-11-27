#pragma once

#include "Benchmark.h"

#include <QString>
#include <QWidget>
#include <vector>

class ChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit ChartWidget(QWidget* parent = nullptr);

    void setSeries(const std::vector<bench::Series>& series, const QString& title,
                   const QString& xLabel, const QString& yLabel);
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    static QString formatValue(double value);

    std::vector<bench::Series> series_;
    QString title_;
    QString xLabel_;
    QString yLabel_;
};
