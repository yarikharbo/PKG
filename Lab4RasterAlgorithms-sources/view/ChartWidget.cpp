#include "ChartWidget.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace {

const QColor kColors[] = {
    QColor(21, 101, 192),
    QColor(230, 81, 0),
    QColor(46, 125, 50),
    QColor(198, 40, 40),
    QColor(106, 27, 154),
    QColor(0, 131, 143),
};

} // namespace

ChartWidget::ChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(480, 300);
}

void ChartWidget::setSeries(const std::vector<bench::Series>& series, const QString& title,
                            const QString& xLabel, const QString& yLabel) {
    series_ = series;
    title_ = title;
    xLabel_ = xLabel;
    yLabel_ = yLabel;
    update();
}

void ChartWidget::clear() {
    series_.clear();
    update();
}

QString ChartWidget::formatValue(double value) {
    const double absValue = std::abs(value);
    if (absValue >= 1000000.0) {
        return QString::number(value / 1000000.0, 'f', 1) + QStringLiteral("M");
    }
    if (absValue >= 1000.0) {
        return QString::number(value / 1000.0, 'f', 0) + QStringLiteral("k");
    }
    if (absValue >= 100.0) return QString::number(value, 'f', 0);
    if (absValue >= 10.0) return QString::number(value, 'f', 1);
    if (absValue >= 1.0) return QString::number(value, 'f', 2);
    return QString::number(value, 'f', 3);
}

void ChartWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), Qt::white);

    const int leftMargin = 62;
    const int rightMargin = 18;
    const int topMargin = 42;
    const int bottomMargin = 46;
    const QRect plot(leftMargin, topMargin,
                     std::max(10, width() - leftMargin - rightMargin),
                     std::max(10, height() - topMargin - bottomMargin));

    painter.setPen(QColor(40, 50, 60));
    QFont titleFont = painter.font();
    titleFont.setPointSize(10);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.drawText(QRect(0, 6, width(), 26), Qt::AlignCenter, title_);

    if (series_.empty()) {
        painter.setPen(QColor(120, 130, 140));
        painter.drawText(plot, Qt::AlignCenter, QStringLiteral("Данных пока нет — запустите тест"));
        return;
    }

    double maxX = 0.0;
    double maxY = 0.0;
    for (const bench::Series& s : series_) {
        for (const auto& point : s.points) {
            maxX = std::max(maxX, point.first);
            maxY = std::max(maxY, point.second);
        }
    }
    if (maxX <= 0.0) maxX = 1.0;
    if (maxY <= 0.0) maxY = 1.0;
    maxX *= 1.06;
    maxY *= 1.12;

    const double scaleX = plot.width() / maxX;
    const double scaleY = plot.height() / maxY;
    auto mapPoint = [&](double x, double y) {
        return QPointF(plot.left() + x * scaleX, plot.bottom() - y * scaleY);
    };

    // Сетка и подписи осей.
    painter.setFont(QFont(painter.font().family(), 8));
    const QFontMetrics metrics(painter.font());
    painter.setPen(QPen(QColor(210, 218, 226), 1));
    for (int i = 0; i <= 5; ++i) {
        const double xValue = maxX * i / 5.0;
        const double yValue = maxY * i / 5.0;
        const QPointF bottom = mapPoint(xValue, 0.0);
        const QPointF left = mapPoint(0.0, yValue);
        painter.setPen(QPen(QColor(220, 226, 232), 1, Qt::DashLine));
        painter.drawLine(bottom, QPointF(bottom.x(), plot.top()));
        painter.drawLine(left, QPointF(plot.right(), left.y()));
        painter.setPen(QColor(80, 90, 100));
        const QString xText = formatValue(xValue);
        painter.drawText(bottom.x() - metrics.horizontalAdvance(xText) / 2,
                         plot.bottom() + metrics.ascent() + 6, xText);
        const QString yText = formatValue(yValue);
        painter.drawText(plot.left() - metrics.horizontalAdvance(yText) - 8,
                         left.y() + metrics.ascent() / 2 - 1, yText);
    }

    painter.setPen(QPen(QColor(70, 80, 90), 1.5));
    painter.drawLine(plot.bottomLeft(), plot.bottomRight());
    painter.drawLine(plot.bottomLeft(), plot.topLeft());

    painter.setPen(QColor(60, 70, 80));
    painter.drawText(QRect(plot.left(), height() - 24, plot.width(), 20), Qt::AlignCenter, xLabel_);
    painter.save();
    painter.translate(14, plot.center().y());
    painter.rotate(-90);
    painter.drawText(QRect(-plot.height() / 2, -10, plot.height(), 20), Qt::AlignCenter, yLabel_);
    painter.restore();

    // Легенда.
    int legendX = plot.right() - 6;
    int legendY = plot.top() + 4;
    painter.setFont(QFont(painter.font().family(), 8));
    const QFontMetrics legendMetrics(painter.font());
    int legendWidth = 0;
    for (const bench::Series& s : series_) {
        legendWidth = std::max(legendWidth, legendMetrics.horizontalAdvance(QString::fromStdString(s.title)));
    }
    legendWidth += 24;
    const int legendHeight = static_cast<int>(series_.size()) * 16 + 8;
    QRect legendRect(legendX - legendWidth, legendY, legendWidth, legendHeight);
    painter.fillRect(legendRect, QColor(255, 255, 255, 225));
    painter.setPen(QColor(210, 218, 226));
    painter.drawRect(legendRect);

    // Кривые.
    for (size_t index = 0; index < series_.size(); ++index) {
        const bench::Series& s = series_[index];
        if (s.points.empty()) continue;
        const QColor color = kColors[index % (sizeof(kColors) / sizeof(kColors[0]))];
        painter.setPen(QPen(color, 2));
        QPainterPath path;
        for (size_t i = 0; i < s.points.size(); ++i) {
            const QPointF point = mapPoint(s.points[i].first, s.points[i].second);
            if (i == 0) path.moveTo(point);
            else path.lineTo(point);
        }
        painter.drawPath(path);
        painter.setBrush(color);
        for (const auto& point : s.points) {
            painter.drawEllipse(mapPoint(point.first, point.second), 2.5, 2.5);
        }
        painter.setBrush(Qt::NoBrush);

        const int itemY = legendY + 4 + static_cast<int>(index) * 16;
        painter.fillRect(legendX - legendWidth + 6, itemY + 5, 10, 4, color);
        painter.setPen(QColor(45, 55, 65));
        painter.drawText(legendX - legendWidth + 20, itemY + 11, QString::fromStdString(s.title));
    }
}
