#pragma once

#include "core/types.hpp"

#include <QWidget>

#include <cstdint>
#include <optional>
#include <vector>

class QComboBox;
class QPushButton;
class QTableWidget;

namespace seeitall::gui {

class BarChartWidget;

/// Side-by-side comparison of two selected applications (metrics table + comparison bar chart).
class ComparisonWidget : public QWidget {
    Q_OBJECT

public:
    struct AppMetrics {
        seeitall::core::ProcessInfo process;
        seeitall::core::AppIdentity identity;
        uint32_t processCount = 1;
        uint64_t totalRamBytes = 0;
        double totalCpuPercent = 0.0;
        std::optional<uint64_t> diskFootprintBytes;
    };

    explicit ComparisonWidget(QWidget* parent = nullptr);

    void setAvailableProcesses(const std::vector<seeitall::core::ProcessInfo>& processes);
    void setComparisonMetrics(const AppMetrics& appA, const AppMetrics& appB);

signals:
    void compareRequested(uint32_t pidA, uint32_t pidB);

private slots:
    void onCompareClicked();

private:
    void populateCombo(QComboBox* combo, const std::vector<seeitall::core::ProcessInfo>& processes);
    void setTableRow(int row, const QString& metric, const QString& valA, const QString& valB);

    QComboBox* appACombo_ = nullptr;
    QComboBox* appBCombo_ = nullptr;
    QPushButton* compareButton_ = nullptr;
    QTableWidget* metricsTable_ = nullptr;
    BarChartWidget* comparisonChart_ = nullptr;
};

} // namespace seeitall::gui
