#include "gui/chart_widgets.hpp"
#include "gui/format_utils.hpp"
#include "qcustomplot.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <numeric>

namespace seeitall::gui {

namespace {

const std::vector<QColor>& chartPalette() {
    static const std::vector<QColor> kPalette = {
        QColor(59, 130, 246),   // Blue
        QColor(16, 185, 129),   // Emerald
        QColor(245, 158, 11),   // Amber
        QColor(139, 92, 246),   // Violet
        QColor(236, 72, 153),   // Pink
        QColor(6, 182, 212),    // Cyan
        QColor(249, 115, 22),   // Orange
        QColor(132, 204, 22),   // Lime
        QColor(99, 102, 241),   // Indigo
        QColor(148, 163, 184)   // Slate
    };
    return kPalette;
}

void styleDarkPlot(QCustomPlot* plot, const QString& title) {
    const QColor bgColor(28, 31, 38);
    const QColor axisColor(130, 140, 158);
    const QColor gridColor(46, 51, 64);
    const QColor textColor(226, 232, 240);

    plot->setBackground(QBrush(bgColor));
    plot->axisRect()->setBackground(QBrush(QColor(24, 26, 32)));

    auto styleAxis = [&](QCPAxis* axis) {
        axis->setBasePen(QPen(axisColor, 1));
        axis->setTickPen(QPen(axisColor, 1));
        axis->setSubTickPen(QPen(gridColor, 1));
        axis->setTickLabelColor(textColor);
        axis->setLabelColor(textColor);
        axis->grid()->setPen(QPen(gridColor, 1, Qt::DotLine));
        axis->grid()->setZeroLinePen(QPen(axisColor, 1, Qt::SolidLine));
    };

    styleAxis(plot->xAxis);
    styleAxis(plot->yAxis);

    if (!title.isEmpty()) {
        plot->plotLayout()->insertRow(0);
        auto* titleElement = new QCPTextElement(plot, title, QFont(QStringLiteral("Segoe UI"), 10, QFont::DemiBold));
        titleElement->setTextColor(textColor);
        plot->plotLayout()->addElement(0, 0, titleElement);
    }

    plot->legend->setVisible(true);
    plot->legend->setBrush(QBrush(QColor(32, 35, 43, 220)));
    plot->legend->setBorderPen(QPen(QColor(55, 62, 77)));
    plot->legend->setTextColor(textColor);
    plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
}

} // namespace

// ============================================================================
// TimeSeriesChartWidget
// ============================================================================

TimeSeriesChartWidget::TimeSeriesChartWidget(const QString& title,
                                             const QString& yAxisLabel,
                                             QWidget* parent)
    : QWidget(parent)
    , plot_(new QCustomPlot(this)) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(plot_);

    styleDarkPlot(plot_, title);

    QSharedPointer<QCPAxisTickerDateTime> dateTicker(new QCPAxisTickerDateTime);
    dateTicker->setDateTimeFormat(QStringLiteral("hh:mm:ss"));
    plot_->xAxis->setTicker(dateTicker);
    plot_->yAxis->setLabel(yAxisLabel);
    plot_->axisRect()->insetLayout()->setInsetAlignment(0, Qt::AlignTop | Qt::AlignLeft);
}

int TimeSeriesChartWidget::addSeries(const QString& name, const QColor& color, bool fillArea) {
    QCPGraph* graph = plot_->addGraph();
    graph->setName(name);
    graph->setPen(QPen(color, 2.0));
    if (fillArea) {
        QColor fillColor = color;
        fillColor.setAlpha(45);
        graph->setBrush(QBrush(fillColor));
    }
    return plot_->graphCount() - 1;
}

void TimeSeriesChartWidget::setSeriesData(int seriesIndex,
                                          const QVector<double>& timestampsSec,
                                          const QVector<double>& values) {
    if (seriesIndex < 0 || seriesIndex >= plot_->graphCount()) {
        return;
    }

    plot_->graph(seriesIndex)->setData(timestampsSec, values);
    plot_->xAxis->rescale();

    if (fixedYRange_) {
        plot_->yAxis->setRange(fixedYMin_, fixedYMax_);
    } else {
        plot_->yAxis->rescale();
        const QCPRange range = plot_->yAxis->range();
        const double upper = std::max(1.0, range.upper * 1.15);
        plot_->yAxis->setRange(0.0, upper);
    }

    plot_->replot(QCustomPlot::rpQueuedReplot);
}

void TimeSeriesChartWidget::setFixedYRange(double minVal, double maxVal) {
    fixedYRange_ = true;
    fixedYMin_ = minVal;
    fixedYMax_ = maxVal;
    plot_->yAxis->setRange(minVal, maxVal);
}

void TimeSeriesChartWidget::clearData() {
    for (int i = 0; i < plot_->graphCount(); ++i) {
        plot_->graph(i)->data()->clear();
    }
    plot_->replot(QCustomPlot::rpQueuedReplot);
}

// ============================================================================
// BarChartWidget
// ============================================================================

BarChartWidget::BarChartWidget(const QString& title, QWidget* parent)
    : QWidget(parent)
    , plot_(new QCustomPlot(this)) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(plot_);

    styleDarkPlot(plot_, title);
    plot_->xAxis->setTickLabelRotation(-25);
}

void BarChartWidget::setData(const QStringList& labels,
                             const QVector<double>& values,
                             const QString& yAxisLabel,
                             const QColor& barColor) {
    plot_->clearPlottables();
    plot_->yAxis->setLabel(yAxisLabel);
    plot_->legend->setVisible(false);

    QSharedPointer<QCPAxisTickerText> textTicker(new QCPAxisTickerText);
    QVector<double> ticks;
    ticks.reserve(labels.size());
    for (int i = 0; i < labels.size(); ++i) {
        const double x = static_cast<double>(i + 1);
        ticks.append(x);
        textTicker->addTick(x, labels[i]);
    }
    plot_->xAxis->setTicker(textTicker);
    plot_->xAxis->setRange(0.2, std::max(1.8, static_cast<double>(labels.size()) + 0.8));

    auto* bars = new QCPBars(plot_->xAxis, plot_->yAxis);
    bars->setWidth(0.6);
    bars->setPen(QPen(barColor.lighter(120)));
    bars->setBrush(QBrush(barColor));
    bars->setData(ticks, values);

    plot_->yAxis->rescale();
    const double maxY = std::max(1.0, plot_->yAxis->range().upper * 1.15);
    plot_->yAxis->setRange(0.0, maxY);
    plot_->replot(QCustomPlot::rpQueuedReplot);
}

void BarChartWidget::setComparisonData(const QStringList& labels,
                                       const QString& seriesAName,
                                       const QVector<double>& seriesA,
                                       const QString& seriesBName,
                                       const QVector<double>& seriesB,
                                       const QString& yAxisLabel) {
    plot_->clearPlottables();
    plot_->yAxis->setLabel(yAxisLabel);
    plot_->legend->setVisible(true);

    QSharedPointer<QCPAxisTickerText> textTicker(new QCPAxisTickerText);
    QVector<double> ticks;
    ticks.reserve(labels.size());
    for (int i = 0; i < labels.size(); ++i) {
        const double x = static_cast<double>(i + 1);
        ticks.append(x);
        textTicker->addTick(x, labels[i]);
    }
    plot_->xAxis->setTicker(textTicker);
    plot_->xAxis->setRange(0.2, std::max(1.8, static_cast<double>(labels.size()) + 0.8));

    auto* group = new QCPBarsGroup(plot_);

    auto* barsA = new QCPBars(plot_->xAxis, plot_->yAxis);
    barsA->setName(seriesAName);
    barsA->setWidth(0.32);
    barsA->setPen(QPen(QColor(96, 165, 250)));
    barsA->setBrush(QBrush(QColor(59, 130, 246)));
    barsA->setData(ticks, seriesA);
    barsA->setBarsGroup(group);

    auto* barsB = new QCPBars(plot_->xAxis, plot_->yAxis);
    barsB->setName(seriesBName);
    barsB->setWidth(0.32);
    barsB->setPen(QPen(QColor(52, 211, 153)));
    barsB->setBrush(QBrush(QColor(16, 185, 129)));
    barsB->setData(ticks, seriesB);
    barsB->setBarsGroup(group);

    plot_->yAxis->rescale();
    const double maxY = std::max(1.0, plot_->yAxis->range().upper * 1.2);
    plot_->yAxis->setRange(0.0, maxY);
    plot_->replot(QCustomPlot::rpQueuedReplot);
}

void BarChartWidget::clearData() {
    plot_->clearPlottables();
    plot_->replot(QCustomPlot::rpQueuedReplot);
}

// ============================================================================
// PieChartWidget
// ============================================================================

PieChartWidget::PieChartWidget(QWidget* parent)
    : QWidget(parent) {
    setMouseTracking(true);
    setMinimumSize(260, 200);
}

QSize PieChartWidget::minimumSizeHint() const {
    return QSize(260, 200);
}

void PieChartWidget::setSlices(std::vector<Slice> slices) {
    slices_ = std::move(slices);
    totalValue_ = 0;
    const auto& palette = chartPalette();
    for (size_t i = 0; i < slices_.size(); ++i) {
        totalValue_ += slices_[i].value;
        if (!slices_[i].color.isValid()) {
            slices_[i].color = palette[i % palette.size()];
        }
    }
    hoveredIndex_ = -1;
    update();
}

void PieChartWidget::setFromExtensionMap(const std::unordered_map<std::string, uint64_t>& sizeByExtension,
                                         int maxSlices) {
    std::vector<std::pair<QString, uint64_t>> sorted;
    sorted.reserve(sizeByExtension.size());
    for (const auto& [ext, bytes] : sizeByExtension) {
        if (bytes > 0) {
            sorted.emplace_back(QString::fromStdString(ext.empty() ? "(none)" : ext), bytes);
        }
    }

    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    std::vector<Slice> slices;
    const auto& palette = chartPalette();
    uint64_t otherBytes = 0;
    for (size_t i = 0; i < sorted.size(); ++i) {
        if (static_cast<int>(i) < maxSlices - 1) {
            slices.push_back({sorted[i].first, sorted[i].second, palette[i % palette.size()]});
        } else {
            otherBytes += sorted[i].second;
        }
    }
    if (otherBytes > 0) {
        slices.push_back({QStringLiteral("Other"), otherBytes, QColor(100, 116, 139)});
    }
    setSlices(std::move(slices));
}

void PieChartWidget::clear() {
    slices_.clear();
    totalValue_ = 0;
    hoveredIndex_ = -1;
    update();
}

void PieChartWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.fillRect(rect(), QColor(28, 31, 38));

    if (slices_.empty() || totalValue_ == 0) {
        painter.setPen(QColor(148, 163, 184));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No file-type data"));
        return;
    }

    const int legendWidth = std::min(150, width() / 2);
    const int pieAvailW = std::max(80, width() - legendWidth - 24);
    const int pieAvailH = std::max(80, height() - 24);
    const int diameter = std::min(pieAvailW, pieAvailH);

    pieRect_ = QRectF(12.0 + (pieAvailW - diameter) / 2.0,
                      12.0 + (pieAvailH - diameter) / 2.0,
                      diameter,
                      diameter);

    double startAngleDeg = 90.0;
    for (size_t i = 0; i < slices_.size(); ++i) {
        const double fraction = static_cast<double>(slices_[i].value) / static_cast<double>(totalValue_);
        const double spanDeg = fraction * 360.0;

        QColor fill = slices_[i].color;
        if (static_cast<int>(i) == hoveredIndex_) {
            fill = fill.lighter(120);
        }

        painter.setPen(QPen(QColor(24, 26, 32), 1.5));
        painter.setBrush(fill);
        painter.drawPie(pieRect_,
                        static_cast<int>(std::round(startAngleDeg * 16.0)),
                        static_cast<int>(std::round(-spanDeg * 16.0)));

        startAngleDeg -= spanDeg;
    }

    // Donut hole
    const double holeSize = diameter * 0.48;
    const QRectF holeRect(pieRect_.center().x() - holeSize / 2.0,
                          pieRect_.center().y() - holeSize / 2.0,
                          holeSize,
                          holeSize);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(28, 31, 38));
    painter.drawEllipse(holeRect);

    painter.setPen(QColor(226, 232, 240));
    QFont centerFont = painter.font();
    centerFont.setPointSize(9);
    centerFont.setBold(true);
    painter.setFont(centerFont);
    painter.drawText(holeRect, Qt::AlignCenter, formatBytes(totalValue_));

    // Legend on the right
    QFont legendFont = painter.font();
    legendFont.setPointSize(8);
    legendFont.setBold(false);
    painter.setFont(legendFont);

    const int legendX = width() - legendWidth;
    int y = 16;
    for (size_t i = 0; i < slices_.size() && y + 16 < height(); ++i) {
        painter.setBrush(slices_[i].color);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(QRectF(legendX, y + 3, 10, 10), 2, 2);

        const double pct = 100.0 * static_cast<double>(slices_[i].value) / static_cast<double>(totalValue_);
        const QString text = QStringLiteral("%1 (%2%)")
                                 .arg(slices_[i].label)
                                 .arg(pct, 0, 'f', 1);
        painter.setPen(static_cast<int>(i) == hoveredIndex_ ? Qt::white : QColor(203, 213, 225));
        painter.drawText(QRectF(legendX + 16, y, legendWidth - 20, 16),
                         Qt::AlignVCenter | Qt::AlignLeft,
                         painter.fontMetrics().elidedText(text, Qt::ElideRight, legendWidth - 20));
        y += 20;
    }
}

int PieChartWidget::sliceAt(const QPointF& pos) const {
    if (slices_.empty() || totalValue_ == 0 || !pieRect_.contains(pos)) {
        return -1;
    }
    const QPointF center = pieRect_.center();
    const double dx = pos.x() - center.x();
    const double dy = pos.y() - center.y();
    const double dist = std::hypot(dx, dy);
    const double radius = pieRect_.width() / 2.0;
    if (dist > radius || dist < radius * 0.48) {
        return -1;
    }

    // Angle clockwise from 12 o'clock (0..360)
    double angleDeg = std::atan2(dx, -dy) * 180.0 / 3.14159265358979323846;
    if (angleDeg < 0.0) {
        angleDeg += 360.0;
    }

    double accum = 0.0;
    for (size_t i = 0; i < slices_.size(); ++i) {
        const double span = 360.0 * static_cast<double>(slices_[i].value) / static_cast<double>(totalValue_);
        if (angleDeg >= accum && angleDeg <= accum + span) {
            return static_cast<int>(i);
        }
        accum += span;
    }
    return -1;
}

void PieChartWidget::mouseMoveEvent(QMouseEvent* event) {
    const int idx = sliceAt(event->position());
    if (idx != hoveredIndex_) {
        hoveredIndex_ = idx;
        update();
    }
    if (idx >= 0 && static_cast<size_t>(idx) < slices_.size() && totalValue_ > 0) {
        const auto& s = slices_[static_cast<size_t>(idx)];
        const double pct = 100.0 * static_cast<double>(s.value) / static_cast<double>(totalValue_);
        QToolTip::showText(event->globalPosition().toPoint(),
                           QStringLiteral("%1: %2 (%3%)")
                               .arg(s.label, formatBytes(s.value))
                               .arg(pct, 0, 'f', 1),
                           this);
    } else {
        QToolTip::hideText();
    }
}

void PieChartWidget::leaveEvent(QEvent* /*event*/) {
    if (hoveredIndex_ != -1) {
        hoveredIndex_ = -1;
        update();
    }
    QToolTip::hideText();
}

// ============================================================================
// SquarifiedTreemapWidget
// ============================================================================

SquarifiedTreemapWidget::SquarifiedTreemapWidget(QWidget* parent)
    : QWidget(parent) {
    setMouseTracking(true);
    setMinimumSize(300, 220);
}

QSize SquarifiedTreemapWidget::minimumSizeHint() const {
    return QSize(300, 220);
}

void SquarifiedTreemapWidget::setItems(std::vector<Item> items) {
    items_.clear();
    totalValue_ = 0;
    const auto& palette = chartPalette();

    for (auto& item : items) {
        if (item.value > 0) {
            totalValue_ += item.value;
            items_.push_back(std::move(item));
        }
    }

    std::sort(items_.begin(), items_.end(),
              [](const Item& a, const Item& b) { return a.value > b.value; });

    for (size_t i = 0; i < items_.size(); ++i) {
        if (!items_[i].color.isValid()) {
            items_[i].color = palette[i % palette.size()];
        }
    }

    hoveredIndex_ = -1;
    recomputeLayout();
    update();
}

void SquarifiedTreemapWidget::setFromDiskSummary(const seeitall::core::DiskScanSummary& summary, int maxItems) {
    std::vector<Item> items;
    const auto& palette = chartPalette();

    // Aggregate top-level children of rootPath for a clear footprint treemap.
    const std::filesystem::path rootPath(summary.rootPath);
    std::unordered_map<std::string, uint64_t> topBuckets;

    for (const auto& entry : summary.allEntries) {
        if (entry.isDirectory || entry.sizeBytes == 0) {
            continue;
        }
        std::error_code ec;
        const std::filesystem::path rel = std::filesystem::relative(entry.path, rootPath, ec);
        if (ec || rel.empty()) {
            continue;
        }
        const std::string topName = rel.begin()->string();
        topBuckets[topName] += entry.sizeBytes;
    }

    std::vector<std::pair<std::string, uint64_t>> sorted(topBuckets.begin(), topBuckets.end());
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    const size_t limit = std::min(sorted.size(), static_cast<size_t>(std::max(1, maxItems)));
    for (size_t i = 0; i < limit; ++i) {
        const QString name = QString::fromStdString(sorted[i].first);
        const QString fullPath = QString::fromStdString((rootPath / sorted[i].first).string());
        items.push_back({name, fullPath, sorted[i].second, palette[i % palette.size()]});
    }

    setItems(std::move(items));
}

void SquarifiedTreemapWidget::clear() {
    items_.clear();
    cells_.clear();
    totalValue_ = 0;
    hoveredIndex_ = -1;
    update();
}

void SquarifiedTreemapWidget::recomputeLayout() {
    cells_.clear();
    if (items_.empty() || totalValue_ == 0 || width() <= 4 || height() <= 4) {
        return;
    }

    const QRectF bounds(4.0, 4.0, static_cast<double>(width() - 8), static_cast<double>(height() - 8));
    std::vector<Item> row;
    squarify(items_, 0, row, bounds, totalValue_);
}

double SquarifiedTreemapWidget::worstAspectRatio(const std::vector<Item>& row,
                                                 double sideLength,
                                                 double totalArea,
                                                 uint64_t totalValue) {
    if (row.empty() || sideLength <= 0.0 || totalValue == 0) {
        return std::numeric_limits<double>::max();
    }

    double sumArea = 0.0;
    double minArea = std::numeric_limits<double>::max();
    double maxArea = 0.0;
    for (const auto& item : row) {
        const double area = totalArea * (static_cast<double>(item.value) / static_cast<double>(totalValue));
        sumArea += area;
        minArea = std::min(minArea, area);
        maxArea = std::max(maxArea, area);
    }

    if (minArea <= 0.0 || sumArea <= 0.0) {
        return std::numeric_limits<double>::max();
    }

    const double s2 = sumArea * sumArea;
    const double w2 = sideLength * sideLength;
    return std::max((w2 * maxArea) / s2, s2 / (w2 * minArea));
}

void SquarifiedTreemapWidget::layoutRow(const std::vector<Item>& row,
                                        QRectF& bounds,
                                        double totalArea,
                                        uint64_t totalValue) {
    if (row.empty() || totalValue == 0) {
        return;
    }

    double rowArea = 0.0;
    for (const auto& item : row) {
        rowArea += totalArea * (static_cast<double>(item.value) / static_cast<double>(totalValue));
    }

    const bool horizontalStrip = bounds.width() < bounds.height();
    if (horizontalStrip) {
        const double stripHeight = (bounds.width() > 0.0) ? (rowArea / bounds.width()) : 0.0;
        double x = bounds.left();
        for (const auto& item : row) {
            const double itemArea = totalArea * (static_cast<double>(item.value) / static_cast<double>(totalValue));
            const double w = (stripHeight > 0.0) ? (itemArea / stripHeight) : 0.0;
            cells_.push_back({item, QRectF(x, bounds.top(), w, stripHeight)});
            x += w;
        }
        bounds.setTop(bounds.top() + stripHeight);
    } else {
        const double stripWidth = (bounds.height() > 0.0) ? (rowArea / bounds.height()) : 0.0;
        double y = bounds.top();
        for (const auto& item : row) {
            const double itemArea = totalArea * (static_cast<double>(item.value) / static_cast<double>(totalValue));
            const double h = (stripWidth > 0.0) ? (itemArea / stripWidth) : 0.0;
            cells_.push_back({item, QRectF(bounds.left(), y, stripWidth, h)});
            y += h;
        }
        bounds.setLeft(bounds.left() + stripWidth);
    }
}

void SquarifiedTreemapWidget::squarify(const std::vector<Item>& items,
                                       size_t startIdx,
                                       std::vector<Item>& row,
                                       QRectF bounds,
                                       uint64_t remainingValue) {
    if (startIdx >= items.size()) {
        if (!row.empty()) {
            layoutRow(row, bounds, bounds.width() * bounds.height(), remainingValue);
        }
        return;
    }

    const double shortSide = std::min(bounds.width(), bounds.height());
    const double currentBoundsArea = bounds.width() * bounds.height();

    if (row.empty()) {
        row.push_back(items[startIdx]);
        squarify(items, startIdx + 1, row, bounds, remainingValue);
        return;
    }

    std::vector<Item> candidateRow = row;
    candidateRow.push_back(items[startIdx]);

    const double currentWorst = worstAspectRatio(row, shortSide, currentBoundsArea, remainingValue);
    const double nextWorst = worstAspectRatio(candidateRow, shortSide, currentBoundsArea, remainingValue);

    if (nextWorst <= currentWorst) {
        row.push_back(items[startIdx]);
        squarify(items, startIdx + 1, row, bounds, remainingValue);
    } else {
        uint64_t rowValue = 0;
        for (const auto& item : row) {
            rowValue += item.value;
        }
        layoutRow(row, bounds, currentBoundsArea, remainingValue);
        std::vector<Item> newRow;
        const uint64_t nextRemaining = (remainingValue > rowValue) ? (remainingValue - rowValue) : 0;
        squarify(items, startIdx, newRow, bounds, nextRemaining);
    }
}

void SquarifiedTreemapWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), QColor(24, 26, 32));

    if (cells_.empty()) {
        painter.setPen(QColor(148, 163, 184));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Run Disk Analysis to view footprint treemap"));
        return;
    }

    QFont labelFont = painter.font();
    labelFont.setPointSize(8);
    labelFont.setBold(true);
    painter.setFont(labelFont);

    for (size_t i = 0; i < cells_.size(); ++i) {
        const auto& cell = cells_[i];
        const QRectF r = cell.rect.adjusted(1.0, 1.0, -1.0, -1.0);
        if (r.width() < 1.0 || r.height() < 1.0) {
            continue;
        }

        QColor fill = cell.item.color;
        fill.setAlpha(205);
        if (static_cast<int>(i) == hoveredIndex_) {
            fill = fill.lighter(125);
        }

        painter.setPen(QPen(QColor(20, 22, 28), 1.0));
        painter.setBrush(fill);
        painter.drawRoundedRect(r, 3.0, 3.0);

        if (r.width() > 54.0 && r.height() > 26.0) {
            painter.setPen(Qt::white);
            const QRectF textRect = r.adjusted(5.0, 4.0, -5.0, -4.0);
            const QString elidedName = painter.fontMetrics().elidedText(
                cell.item.label, Qt::ElideRight, static_cast<int>(textRect.width()));
            const QString sizeStr = formatBytes(cell.item.value);
            painter.drawText(textRect, Qt::AlignTop | Qt::AlignLeft, elidedName);

            if (r.height() > 40.0) {
                painter.setPen(QColor(235, 240, 248, 215));
                painter.drawText(textRect.adjusted(0, 15, 0, 0), Qt::AlignTop | Qt::AlignLeft, sizeStr);
            }
        }
    }
}

void SquarifiedTreemapWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    recomputeLayout();
}

void SquarifiedTreemapWidget::mouseMoveEvent(QMouseEvent* event) {
    const QPointF pos = event->position();
    int found = -1;
    for (size_t i = 0; i < cells_.size(); ++i) {
        if (cells_[i].rect.contains(pos)) {
            found = static_cast<int>(i);
            break;
        }
    }

    if (found != hoveredIndex_) {
        hoveredIndex_ = found;
        update();
    }

    if (found >= 0 && static_cast<size_t>(found) < cells_.size() && totalValue_ > 0) {
        const auto& item = cells_[static_cast<size_t>(found)].item;
        const double pct = 100.0 * static_cast<double>(item.value) / static_cast<double>(totalValue_);
        QToolTip::showText(event->globalPosition().toPoint(),
                           QStringLiteral("%1\nSize: %2 (%3%)\n%4")
                               .arg(item.label, formatBytes(item.value))
                               .arg(pct, 0, 'f', 1)
                               .arg(item.fullPath),
                           this);
    } else {
        QToolTip::hideText();
    }
}

void SquarifiedTreemapWidget::leaveEvent(QEvent* /*event*/) {
    if (hoveredIndex_ != -1) {
        hoveredIndex_ = -1;
        update();
    }
    QToolTip::hideText();
}

} // namespace seeitall::gui
