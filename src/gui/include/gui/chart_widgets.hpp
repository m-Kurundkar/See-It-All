#pragma once

#include "core/types.hpp"

#include <QColor>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <cstdint>
#include <unordered_map>
#include <vector>

class QCustomPlot;

namespace seeitall::gui {

/// Rolling time-series chart wrapping QCustomPlot for RAM, CPU, and Disk I/O curves.
class TimeSeriesChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit TimeSeriesChartWidget(const QString& title,
                                   const QString& yAxisLabel,
                                   QWidget* parent = nullptr);

    int addSeries(const QString& name, const QColor& color, bool fillArea = false);
    void setSeriesData(int seriesIndex, const QVector<double>& timestampsSec, const QVector<double>& values);
    void setFixedYRange(double minVal, double maxVal);
    void clearData();

private:
    QCustomPlot* plot_ = nullptr;
    bool fixedYRange_ = false;
    double fixedYMin_ = 0.0;
    double fixedYMax_ = 100.0;
};

/// Bar chart wrapping QCustomPlot for top extensions, largest directories, or comparisons.
class BarChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit BarChartWidget(const QString& title, QWidget* parent = nullptr);

    void setData(const QStringList& labels,
                 const QVector<double>& values,
                 const QString& yAxisLabel,
                 const QColor& barColor = QColor(59, 130, 246));

    void setComparisonData(const QStringList& labels,
                           const QString& seriesAName,
                           const QVector<double>& seriesA,
                           const QString& seriesBName,
                           const QVector<double>& seriesB,
                           const QString& yAxisLabel);

    void clearData();

private:
    QCustomPlot* plot_ = nullptr;
};

/// Custom QPainter donut/pie chart for file-type distribution.
class PieChartWidget : public QWidget {
    Q_OBJECT

public:
    struct Slice {
        QString label;
        uint64_t value = 0;
        QColor color;
    };

    explicit PieChartWidget(QWidget* parent = nullptr);

    void setSlices(std::vector<Slice> slices);
    void setFromExtensionMap(const std::unordered_map<std::string, uint64_t>& sizeByExtension,
                             int maxSlices = 8);
    void clear();

    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    int sliceAt(const QPointF& pos) const;

    std::vector<Slice> slices_;
    uint64_t totalValue_ = 0;
    QRectF pieRect_;
    int hoveredIndex_ = -1;
};

/// Custom QPainter squarified treemap widget for disk footprint visualization.
class SquarifiedTreemapWidget : public QWidget {
    Q_OBJECT

public:
    struct Item {
        QString label;
        QString fullPath;
        uint64_t value = 0;
        QColor color;
    };

    explicit SquarifiedTreemapWidget(QWidget* parent = nullptr);

    void setItems(std::vector<Item> items);
    void setFromDiskSummary(const seeitall::core::DiskScanSummary& summary, int maxItems = 40);
    void clear();

    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct LayoutCell {
        Item item;
        QRectF rect;
    };

    void recomputeLayout();
    void squarify(const std::vector<Item>& items,
                  size_t startIdx,
                  std::vector<Item>& row,
                  QRectF bounds,
                  uint64_t remainingValue);
    void layoutRow(const std::vector<Item>& row, QRectF& bounds, double totalArea, uint64_t totalValue);
    static double worstAspectRatio(const std::vector<Item>& row,
                                   double sideLength,
                                   double totalArea,
                                   uint64_t totalValue);

    std::vector<Item> items_;
    std::vector<LayoutCell> cells_;
    uint64_t totalValue_ = 0;
    int hoveredIndex_ = -1;
};

} // namespace seeitall::gui
