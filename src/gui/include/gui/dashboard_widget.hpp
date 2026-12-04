#pragma once

#include "core/types.hpp"

#include <QWidget>

#include <cstdint>
#include <vector>

class QLabel;
class QListWidget;

namespace seeitall::gui {

class TimeSeriesChartWidget;

/// Main dashboard tab displaying app identity, KPI cards, live charts, and correlation events.
class DashboardWidget : public QWidget {
    Q_OBJECT

public:
    explicit DashboardWidget(QWidget* parent = nullptr);

    void setApplication(const seeitall::core::AppIdentity& identity,
                        const seeitall::core::ProcessInfo& proc);
    void updateProcessMetrics(const seeitall::core::ProcessInfo& proc,
                              uint32_t activeProcessCount);
    void updateTimeSeries(const std::vector<seeitall::core::ProcessSnapshot>& history);
    void updateCorrelationEvents(const std::vector<seeitall::core::CorrelationEvent>& events);
    void updateDiskMetrics(const seeitall::core::DiskScanSummary& summary);
    void clearDiskMetrics();

private:
    QWidget* createKpiCard(const QString& title, QLabel** outValueLabel, QLabel** outSubLabel = nullptr);
    void applySourceBadgeStyle(const QString& source);

    // Header
    QLabel* displayNameLabel_ = nullptr;
    QLabel* pidLabel_ = nullptr;
    QLabel* sourceBadgeLabel_ = nullptr;
    QLabel* installPathLabel_ = nullptr;
    QLabel* uptimeLabel_ = nullptr;

    // KPI Cards
    QLabel* kpiRamValue_ = nullptr;
    QLabel* kpiPrivateValue_ = nullptr;
    QLabel* kpiCpuValue_ = nullptr;
    QLabel* kpiDiskFootprintValue_ = nullptr;
    QLabel* kpiFileCountValue_ = nullptr;
    QLabel* kpiLargestFileValue_ = nullptr;
    QLabel* kpiLargestFileSub_ = nullptr;
    QLabel* kpiActiveProcsValue_ = nullptr;

    // Charts & Events
    TimeSeriesChartWidget* ramChart_ = nullptr;
    TimeSeriesChartWidget* cpuChart_ = nullptr;
    TimeSeriesChartWidget* diskIoChart_ = nullptr;
    QListWidget* correlationList_ = nullptr;
};

} // namespace seeitall::gui
