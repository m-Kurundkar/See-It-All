#include "gui/dashboard_widget.hpp"
#include "gui/chart_widgets.hpp"
#include "gui/format_utils.hpp"

#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QSplitter>
#include <QVBoxLayout>

#include <filesystem>

namespace seeitall::gui {

DashboardWidget::DashboardWidget(QWidget* parent)
    : QWidget(parent) {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(10);

    // 1. Application summary header
    auto* headerFrame = new QFrame(this);
    headerFrame->setStyleSheet(QStringLiteral(
        "QFrame { background-color: #20232b; border: 1px solid #323744; border-radius: 6px; }"));
    auto* headerLayout = new QVBoxLayout(headerFrame);
    headerLayout->setContentsMargins(12, 10, 12, 10);
    headerLayout->setSpacing(4);

    auto* topRow = new QHBoxLayout();
    displayNameLabel_ = new QLabel(QStringLiteral("No Process Selected"), headerFrame);
    QFont titleFont = displayNameLabel_->font();
    titleFont.setPointSize(13);
    titleFont.setBold(true);
    displayNameLabel_->setFont(titleFont);
    displayNameLabel_->setStyleSheet(QStringLiteral("border: none; color: #f1f5f9;"));

    sourceBadgeLabel_ = new QLabel(QStringLiteral("PROCESS"), headerFrame);
    sourceBadgeLabel_->setAlignment(Qt::AlignCenter);
    applySourceBadgeStyle(QStringLiteral("process"));

    pidLabel_ = new QLabel(QStringLiteral("PID: -"), headerFrame);
    pidLabel_->setStyleSheet(QStringLiteral("border: none; color: #94a3b8; font-weight: 600;"));

    uptimeLabel_ = new QLabel(QStringLiteral("Uptime: -"), headerFrame);
    uptimeLabel_->setStyleSheet(QStringLiteral("border: none; color: #94a3b8;"));

    topRow->addWidget(displayNameLabel_);
    topRow->addWidget(sourceBadgeLabel_);
    topRow->addStretch(1);
    topRow->addWidget(pidLabel_);
    topRow->addSpacing(14);
    topRow->addWidget(uptimeLabel_);

    installPathLabel_ = new QLabel(QStringLiteral("Path: -"), headerFrame);
    installPathLabel_->setStyleSheet(QStringLiteral("border: none; color: #94a3b8; font-size: 11px;"));
    installPathLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

    headerLayout->addLayout(topRow);
    headerLayout->addWidget(installPathLabel_);
    mainLayout->addWidget(headerFrame);

    // 2. KPI Cards row
    auto* kpiLayout = new QHBoxLayout();
    kpiLayout->setSpacing(8);
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Working Set RAM"), &kpiRamValue_));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Private / Commit"), &kpiPrivateValue_));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("CPU Usage"), &kpiCpuValue_));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Disk Footprint"), &kpiDiskFootprintValue_));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("File Count"), &kpiFileCountValue_));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Largest File"), &kpiLargestFileValue_, &kpiLargestFileSub_));
    kpiLayout->addWidget(createKpiCard(QStringLiteral("Active Processes"), &kpiActiveProcsValue_));
    mainLayout->addLayout(kpiLayout);

    // 3. Charts + Correlation Events
    auto* contentSplitter = new QSplitter(Qt::Vertical, this);

    auto* chartsContainer = new QWidget(contentSplitter);
    auto* chartsGrid = new QGridLayout(chartsContainer);
    chartsGrid->setContentsMargins(0, 0, 0, 0);
    chartsGrid->setSpacing(8);

    ramChart_ = new TimeSeriesChartWidget(QStringLiteral("Memory Usage (MB)"), QStringLiteral("MB"), chartsContainer);
    ramChart_->addSeries(QStringLiteral("Working Set"), QColor(59, 130, 246), true);
    ramChart_->addSeries(QStringLiteral("Private Bytes"), QColor(139, 92, 246), false);

    cpuChart_ = new TimeSeriesChartWidget(QStringLiteral("CPU Utilization (%)"), QStringLiteral("%"), chartsContainer);
    cpuChart_->addSeries(QStringLiteral("CPU %"), QColor(16, 185, 129), true);
    cpuChart_->setFixedYRange(0.0, 100.0);

    diskIoChart_ = new TimeSeriesChartWidget(QStringLiteral("Cumulative Disk I/O (MB)"), QStringLiteral("MB"), chartsContainer);
    diskIoChart_->addSeries(QStringLiteral("Read"), QColor(245, 158, 11), false);
    diskIoChart_->addSeries(QStringLiteral("Write"), QColor(236, 72, 153), false);

    chartsGrid->addWidget(ramChart_, 0, 0);
    chartsGrid->addWidget(cpuChart_, 0, 1);
    chartsGrid->addWidget(diskIoChart_, 0, 2);

    auto* eventsGroup = new QGroupBox(QStringLiteral("Correlation Events (RAM / Disk I/O / Child Activity)"), contentSplitter);
    auto* eventsLayout = new QVBoxLayout(eventsGroup);
    correlationList_ = new QListWidget(eventsGroup);
    correlationList_->setAlternatingRowColors(true);
    eventsLayout->addWidget(correlationList_);

    contentSplitter->addWidget(chartsContainer);
    contentSplitter->addWidget(eventsGroup);
    contentSplitter->setStretchFactor(0, 3);
    contentSplitter->setStretchFactor(1, 1);

    mainLayout->addWidget(contentSplitter, 1);
}

QWidget* DashboardWidget::createKpiCard(const QString& title, QLabel** outValueLabel, QLabel** outSubLabel) {
    auto* card = new QFrame(this);
    card->setStyleSheet(QStringLiteral(
        "QFrame { background-color: #20232b; border: 1px solid #323744; border-radius: 6px; }"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(2);

    auto* titleLbl = new QLabel(title, card);
    titleLbl->setStyleSheet(QStringLiteral("border: none; color: #94a3b8; font-size: 11px;"));

    auto* valueLbl = new QLabel(QStringLiteral("-"), card);
    QFont valFont = valueLbl->font();
    valFont.setPointSize(13);
    valFont.setBold(true);
    valueLbl->setFont(valFont);
    valueLbl->setStyleSheet(QStringLiteral("border: none; color: #f8fafc;"));

    layout->addWidget(titleLbl);
    layout->addWidget(valueLbl);

    if (outSubLabel) {
        auto* subLbl = new QLabel(QString(), card);
        subLbl->setStyleSheet(QStringLiteral("border: none; color: #64748b; font-size: 10px;"));
        layout->addWidget(subLbl);
        *outSubLabel = subLbl;
    }

    *outValueLabel = valueLbl;
    return card;
}

void DashboardWidget::applySourceBadgeStyle(const QString& source) {
    const QString lower = source.toLower();
    QString bg = QStringLiteral("#334155");
    if (lower.contains(QStringLiteral("steam"))) {
        bg = QStringLiteral("#1d4ed8");
    } else if (lower.contains(QStringLiteral("epic"))) {
        bg = QStringLiteral("#475569");
    } else if (lower.contains(QStringLiteral("gog"))) {
        bg = QStringLiteral("#6d28d9");
    } else if (lower.contains(QStringLiteral("registry"))) {
        bg = QStringLiteral("#0f766e");
    }

    sourceBadgeLabel_->setText(source.isEmpty() ? QStringLiteral("PROCESS") : source.toUpper());
    sourceBadgeLabel_->setStyleSheet(QStringLiteral(
        "background-color: %1; color: #f8fafc; border: none; border-radius: 4px; "
        "padding: 2px 8px; font-size: 10px; font-weight: 700;").arg(bg));
}

void DashboardWidget::setApplication(const seeitall::core::AppIdentity& identity,
                                     const seeitall::core::ProcessInfo& proc) {
    const QString display = identity.displayName.empty()
        ? QString::fromStdString(proc.name)
        : QString::fromStdString(identity.displayName);
    displayNameLabel_->setText(display);
    pidLabel_->setText(QStringLiteral("PID: %1").arg(proc.pid));
    applySourceBadgeStyle(QString::fromStdString(identity.source));

    const std::string& path = !identity.installDirectory.empty()
        ? identity.installDirectory
        : (!identity.exePath.empty() ? identity.exePath : proc.exePath);
    installPathLabel_->setText(QStringLiteral("Location: %1").arg(
        path.empty() ? QStringLiteral("Unknown") : QString::fromStdString(path)));
    uptimeLabel_->setText(QStringLiteral("Uptime: %1").arg(formatDuration(proc.uptimeSeconds)));
}

void DashboardWidget::updateProcessMetrics(const seeitall::core::ProcessInfo& proc,
                                           uint32_t activeProcessCount) {
    pidLabel_->setText(QStringLiteral("PID: %1").arg(proc.pid));
    uptimeLabel_->setText(QStringLiteral("Uptime: %1").arg(formatDuration(proc.uptimeSeconds)));

    kpiRamValue_->setText(formatBytes(proc.workingSetBytes));
    kpiPrivateValue_->setText(formatBytes(proc.privateBytes));
    kpiCpuValue_->setText(QStringLiteral("%1%").arg(proc.cpuPercent, 0, 'f', 1));
    kpiActiveProcsValue_->setText(QString::number(activeProcessCount));
}

void DashboardWidget::updateTimeSeries(const std::vector<seeitall::core::ProcessSnapshot>& history) {
    QVector<double> timestamps;
    QVector<double> ramMb;
    QVector<double> privateMb;
    QVector<double> cpuPct;
    QVector<double> diskReadMb;
    QVector<double> diskWriteMb;

    const int n = static_cast<int>(history.size());
    timestamps.reserve(n);
    ramMb.reserve(n);
    privateMb.reserve(n);
    cpuPct.reserve(n);
    diskReadMb.reserve(n);
    diskWriteMb.reserve(n);

    constexpr double kBytesPerMb = 1024.0 * 1024.0;
    for (const auto& snap : history) {
        timestamps.append(static_cast<double>(snap.timestampMs) / 1000.0);
        ramMb.append(static_cast<double>(snap.ramBytes) / kBytesPerMb);
        privateMb.append(static_cast<double>(snap.privateBytes) / kBytesPerMb);
        cpuPct.append(snap.cpuPercent);
        diskReadMb.append(static_cast<double>(snap.diskReadBytes) / kBytesPerMb);
        diskWriteMb.append(static_cast<double>(snap.diskWriteBytes) / kBytesPerMb);
    }

    ramChart_->setSeriesData(0, timestamps, ramMb);
    ramChart_->setSeriesData(1, timestamps, privateMb);
    cpuChart_->setSeriesData(0, timestamps, cpuPct);
    diskIoChart_->setSeriesData(0, timestamps, diskReadMb);
    diskIoChart_->setSeriesData(1, timestamps, diskWriteMb);
}

void DashboardWidget::updateCorrelationEvents(const std::vector<seeitall::core::CorrelationEvent>& events) {
    correlationList_->clear();
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
        const QString timeStr = QDateTime::fromMSecsSinceEpoch(it->timestampMs).toString(QStringLiteral("HH:mm:ss"));
        const QString line = QStringLiteral("[%1] %2  (RAM: %3, Disk Read: %4, Active Children: %5)")
                                 .arg(timeStr,
                                      QString::fromStdString(it->description),
                                      formatSignedBytes(it->ramDeltaBytes),
                                      formatSignedBytes(it->diskReadDeltaBytes))
                                 .arg(it->activeChildCount);
        correlationList_->addItem(line);
    }
}

void DashboardWidget::updateDiskMetrics(const seeitall::core::DiskScanSummary& summary) {
    kpiDiskFootprintValue_->setText(formatBytes(summary.totalSizeBytes));
    kpiFileCountValue_->setText(QString::number(summary.totalFiles));

    if (!summary.largestFiles.empty()) {
        const auto& largest = summary.largestFiles.front();
        kpiLargestFileValue_->setText(formatBytes(largest.sizeBytes));
        if (kpiLargestFileSub_) {
            const QString fname = QString::fromStdString(
                std::filesystem::path(largest.path).filename().string());
            kpiLargestFileSub_->setText(fname);
            kpiLargestFileSub_->setToolTip(QString::fromStdString(largest.path));
        }
    } else {
        kpiLargestFileValue_->setText(QStringLiteral("0 B"));
        if (kpiLargestFileSub_) {
            kpiLargestFileSub_->clear();
        }
    }
}

void DashboardWidget::clearDiskMetrics() {
    kpiDiskFootprintValue_->setText(QStringLiteral("-"));
    kpiFileCountValue_->setText(QStringLiteral("-"));
    kpiLargestFileValue_->setText(QStringLiteral("-"));
    if (kpiLargestFileSub_) {
        kpiLargestFileSub_->clear();
    }
}

} // namespace seeitall::gui
