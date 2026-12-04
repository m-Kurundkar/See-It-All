#pragma once

#include "core/app_resolver.hpp"
#include "core/disk_analyzer.hpp"
#include "core/process_monitor.hpp"
#include "core/resource_collector.hpp"
#include "core/types.hpp"

#include <QMainWindow>

#include <cstdint>
#include <future>
#include <optional>
#include <unordered_map>
#include <vector>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSortFilterProxyModel;
class QTabWidget;
class QTableView;
class QTableWidget;
class QTimer;
class QTreeView;

namespace seeitall::gui {

class BarChartWidget;
class ComparisonWidget;
class DashboardWidget;
class DiskTreeModel;
class PieChartWidget;
class ProcessTableModel;
class ProcessTreeWidget;
class SquarifiedTreemapWidget;

/// Top-level See-It-All application window.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void refreshProcessList();
    void onSearchTextChanged(const QString& text);
    void onProcessSelected(int comboIndex);
    void onPollTimerTick();
    void onAnalyzeDiskClicked();
    void onBrowseDiskClicked();
    void onComparisonRequested(uint32_t pidA, uint32_t pidB);

private:
    void setupToolbar();
    QWidget* createDiskAnalysisTab();
    QWidget* createProcessTab();
    void populateProcessCombo();
    void selectProcess(uint32_t pid);
    void applyDiskSummary(const seeitall::core::DiskScanSummary& summary);
    static uint32_t countTreeNodes(const seeitall::core::ProcessNode& node);

    // Core services
    seeitall::core::ProcessMonitor processMonitor_;
    seeitall::core::AppResolver appResolver_;
    seeitall::core::ResourceCollector resourceCollector_;
    seeitall::core::DiskAnalyzer diskAnalyzer_;

    // State
    std::vector<seeitall::core::ProcessInfo> allProcesses_;
    std::vector<seeitall::core::ProcessNode> currentRoots_;
    uint32_t selectedPid_ = 0;
    seeitall::core::AppIdentity selectedIdentity_;
    std::unordered_map<std::string, seeitall::core::DiskScanSummary> diskCache_;
    std::future<seeitall::core::DiskScanSummary> diskScanFuture_;
    bool diskScanInProgress_ = false;

    // Top bar controls
    QLineEdit* searchEdit_ = nullptr;
    QComboBox* processCombo_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
    QPushButton* analyzeDiskButton_ = nullptr;
    QPushButton* browseDiskButton_ = nullptr;
    QCheckBox* hashDuplicatesCheck_ = nullptr;
    QProgressBar* scanProgressBar_ = nullptr;

    // Tabs & Views
    QTabWidget* tabWidget_ = nullptr;
    DashboardWidget* dashboardWidget_ = nullptr;

    // Disk Analysis tab
    DiskTreeModel* diskTreeModel_ = nullptr;
    QTreeView* diskTreeView_ = nullptr;
    SquarifiedTreemapWidget* treemapWidget_ = nullptr;
    PieChartWidget* pieChartWidget_ = nullptr;
    BarChartWidget* extBarChartWidget_ = nullptr;
    QTableWidget* largestFilesTable_ = nullptr;
    QTableWidget* duplicatesTable_ = nullptr;

    // Process Tree tab
    ProcessTreeWidget* processTreeWidget_ = nullptr;
    ProcessTableModel* processTableModel_ = nullptr;
    QSortFilterProxyModel* processProxyModel_ = nullptr;
    QTableView* processTableView_ = nullptr;

    // Compare tab
    ComparisonWidget* comparisonWidget_ = nullptr;

    // Polling
    QTimer* pollTimer_ = nullptr;
};

} // namespace seeitall::gui
