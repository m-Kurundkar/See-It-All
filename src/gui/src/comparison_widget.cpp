#include "gui/comparison_widget.hpp"
#include "gui/chart_widgets.hpp"
#include "gui/format_utils.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace seeitall::gui {

ComparisonWidget::ComparisonWidget(QWidget* parent)
    : QWidget(parent) {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(10);

    // Selector bar
    auto* selectorBar = new QHBoxLayout();
    selectorBar->setSpacing(8);

    appACombo_ = new QComboBox(this);
    appACombo_->setMinimumWidth(240);
    appBCombo_ = new QComboBox(this);
    appBCombo_->setMinimumWidth(240);

    compareButton_ = new QPushButton(QStringLiteral("Compare Selected"), this);
    connect(compareButton_, &QPushButton::clicked, this, &ComparisonWidget::onCompareClicked);

    selectorBar->addWidget(new QLabel(QStringLiteral("Application A:"), this));
    selectorBar->addWidget(appACombo_, 1);
    selectorBar->addSpacing(12);
    selectorBar->addWidget(new QLabel(QStringLiteral("Application B:"), this));
    selectorBar->addWidget(appBCombo_, 1);
    selectorBar->addSpacing(8);
    selectorBar->addWidget(compareButton_);
    mainLayout->addLayout(selectorBar);

    // Table + Chart splitter
    auto* splitter = new QSplitter(Qt::Vertical, this);

    metricsTable_ = new QTableWidget(9, 3, splitter);
    metricsTable_->setHorizontalHeaderLabels({
        QStringLiteral("Metric"),
        QStringLiteral("Application A"),
        QStringLiteral("Application B")
    });
    metricsTable_->verticalHeader()->setVisible(false);
    metricsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    metricsTable_->setAlternatingRowColors(true);
    metricsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    metricsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    metricsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    metricsTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);

    comparisonChart_ = new BarChartWidget(QStringLiteral("Side-by-Side Resource Comparison"), splitter);

    splitter->addWidget(metricsTable_);
    splitter->addWidget(comparisonChart_);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);

    mainLayout->addWidget(splitter, 1);
}

void ComparisonWidget::setAvailableProcesses(const std::vector<seeitall::core::ProcessInfo>& processes) {
    std::vector<seeitall::core::ProcessInfo> sorted = processes;
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
        return a.workingSetBytes > b.workingSetBytes;
    });

    populateCombo(appACombo_, sorted);
    populateCombo(appBCombo_, sorted);

    if (appBCombo_->count() > 1 && appBCombo_->currentIndex() == appACombo_->currentIndex()) {
        appBCombo_->setCurrentIndex(1);
    }
}

void ComparisonWidget::populateCombo(QComboBox* combo, const std::vector<seeitall::core::ProcessInfo>& processes) {
    const uint32_t previousPid = combo->currentData().toUInt();
    combo->blockSignals(true);
    combo->clear();

    int restoreIndex = 0;
    for (size_t i = 0; i < processes.size(); ++i) {
        const auto& p = processes[i];
        const QString label = QStringLiteral("%1 (PID %2) - %3")
                                  .arg(QString::fromStdString(p.name))
                                  .arg(p.pid)
                                  .arg(formatBytes(p.workingSetBytes));
        combo->addItem(label, QVariant::fromValue(p.pid));
        if (p.pid == previousPid && previousPid != 0) {
            restoreIndex = static_cast<int>(i);
        }
    }
    if (combo->count() > 0) {
        combo->setCurrentIndex(restoreIndex);
    }
    combo->blockSignals(false);
}

void ComparisonWidget::onCompareClicked() {
    if (appACombo_->count() == 0 || appBCombo_->count() == 0) {
        return;
    }
    const uint32_t pidA = appACombo_->currentData().toUInt();
    const uint32_t pidB = appBCombo_->currentData().toUInt();
    if (pidA != 0 && pidB != 0) {
        emit compareRequested(pidA, pidB);
    }
}

void ComparisonWidget::setTableRow(int row, const QString& metric, const QString& valA, const QString& valB) {
    metricsTable_->setItem(row, 0, new QTableWidgetItem(metric));
    auto* itemA = new QTableWidgetItem(valA);
    auto* itemB = new QTableWidgetItem(valB);
    itemA->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    itemB->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    metricsTable_->setItem(row, 1, itemA);
    metricsTable_->setItem(row, 2, itemB);
}

void ComparisonWidget::setComparisonMetrics(const AppMetrics& appA, const AppMetrics& appB) {
    const QString nameA = appA.identity.displayName.empty()
        ? QString::fromStdString(appA.process.name)
        : QString::fromStdString(appA.identity.displayName);
    const QString nameB = appB.identity.displayName.empty()
        ? QString::fromStdString(appB.process.name)
        : QString::fromStdString(appB.identity.displayName);

    metricsTable_->setHorizontalHeaderLabels({
        QStringLiteral("Metric"),
        QStringLiteral("%1 (PID %2)").arg(nameA).arg(appA.process.pid),
        QStringLiteral("%1 (PID %2)").arg(nameB).arg(appB.process.pid)
    });

    setTableRow(0, QStringLiteral("Source"),
                QString::fromStdString(appA.identity.source),
                QString::fromStdString(appB.identity.source));
    setTableRow(1, QStringLiteral("Subtree RAM"),
                formatBytes(appA.totalRamBytes),
                formatBytes(appB.totalRamBytes));
    setTableRow(2, QStringLiteral("Private Bytes"),
                formatBytes(appA.process.privateBytes),
                formatBytes(appB.process.privateBytes));
    setTableRow(3, QStringLiteral("Subtree CPU %"),
                QStringLiteral("%1%").arg(appA.totalCpuPercent, 0, 'f', 1),
                QStringLiteral("%1%").arg(appB.totalCpuPercent, 0, 'f', 1));
    setTableRow(4, QStringLiteral("Active Processes"),
                QString::number(appA.processCount),
                QString::number(appB.processCount));
    setTableRow(5, QStringLiteral("Threads / Handles"),
                QStringLiteral("%1 / %2").arg(appA.process.threadCount).arg(appA.process.handleCount),
                QStringLiteral("%1 / %2").arg(appB.process.threadCount).arg(appB.process.handleCount));
    setTableRow(6, QStringLiteral("Disk Read"),
                formatBytes(appA.process.diskReadBytes),
                formatBytes(appB.process.diskReadBytes));
    setTableRow(7, QStringLiteral("Disk Write"),
                formatBytes(appA.process.diskWriteBytes),
                formatBytes(appB.process.diskWriteBytes));
    setTableRow(8, QStringLiteral("Disk Footprint"),
                appA.diskFootprintBytes ? formatBytes(*appA.diskFootprintBytes) : QStringLiteral("Not scanned"),
                appB.diskFootprintBytes ? formatBytes(*appB.diskFootprintBytes) : QStringLiteral("Not scanned"));

    constexpr double kBytesPerMb = 1024.0 * 1024.0;
    const QStringList labels = {
        QStringLiteral("Subtree RAM (MB)"),
        QStringLiteral("Private RAM (MB)"),
        QStringLiteral("Disk Read (MB)"),
        QStringLiteral("Disk Write (MB)"),
        QStringLiteral("CPU (%)")
    };
    const QVector<double> seriesA = {
        static_cast<double>(appA.totalRamBytes) / kBytesPerMb,
        static_cast<double>(appA.process.privateBytes) / kBytesPerMb,
        static_cast<double>(appA.process.diskReadBytes) / kBytesPerMb,
        static_cast<double>(appA.process.diskWriteBytes) / kBytesPerMb,
        appA.totalCpuPercent
    };
    const QVector<double> seriesB = {
        static_cast<double>(appB.totalRamBytes) / kBytesPerMb,
        static_cast<double>(appB.process.privateBytes) / kBytesPerMb,
        static_cast<double>(appB.process.diskReadBytes) / kBytesPerMb,
        static_cast<double>(appB.process.diskWriteBytes) / kBytesPerMb,
        appB.totalCpuPercent
    };

    comparisonChart_->setComparisonData(labels, nameA, seriesA, nameB, seriesB, QStringLiteral("Value"));
}

} // namespace seeitall::gui
