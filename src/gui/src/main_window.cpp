#include "gui/main_window.hpp"
#include "gui/chart_widgets.hpp"
#include "gui/comparison_widget.hpp"
#include "gui/dashboard_widget.hpp"
#include "gui/disk_tree_model.hpp"
#include "gui/format_utils.hpp"
#include "gui/process_table_model.hpp"
#include "gui/process_tree_widget.hpp"
#include "core/process_tree.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMetaObject>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableView>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <filesystem>

namespace seeitall::gui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("See-It-All: Process and Disk Resource Analyzer"));
    resize(1360, 860);

    setupToolbar();

    tabWidget_ = new QTabWidget(this);
    dashboardWidget_ = new DashboardWidget(tabWidget_);
    tabWidget_->addTab(dashboardWidget_, QStringLiteral("Dashboard"));
    tabWidget_->addTab(createDiskAnalysisTab(), QStringLiteral("Disk Analysis"));
    tabWidget_->addTab(createProcessTab(), QStringLiteral("Process Tree"));

    comparisonWidget_ = new ComparisonWidget(tabWidget_);
    connect(comparisonWidget_, &ComparisonWidget::compareRequested,
            this, &MainWindow::onComparisonRequested);
    tabWidget_->addTab(comparisonWidget_, QStringLiteral("Compare"));

    setCentralWidget(tabWidget_);

    statusBar()->showMessage(QStringLiteral("Ready"));

    pollTimer_ = new QTimer(this);
    pollTimer_->setInterval(1000);
    connect(pollTimer_, &QTimer::timeout, this, &MainWindow::onPollTimerTick);

    refreshProcessList();
    pollTimer_->start();
}

MainWindow::~MainWindow() {
    if (pollTimer_) {
        pollTimer_->stop();
    }
    resourceCollector_.stop();
    if (diskScanFuture_.valid()) {
        diskScanFuture_.wait();
    }
}

void MainWindow::setupToolbar() {
    auto* toolbar = new QToolBar(QStringLiteral("Controls"), this);
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(18, 18));

    auto* barWidget = new QWidget(toolbar);
    auto* layout = new QHBoxLayout(barWidget);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(8);

    searchEdit_ = new QLineEdit(barWidget);
    searchEdit_->setPlaceholderText(QStringLiteral("Filter processes (name or PID)..."));
    searchEdit_->setClearButtonEnabled(true);
    searchEdit_->setMaximumWidth(220);
    connect(searchEdit_, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);

    processCombo_ = new QComboBox(barWidget);
    processCombo_->setMinimumWidth(300);
    connect(processCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onProcessSelected);

    refreshButton_ = new QPushButton(QStringLiteral("Refresh"), barWidget);
    connect(refreshButton_, &QPushButton::clicked, this, &MainWindow::refreshProcessList);

    analyzeDiskButton_ = new QPushButton(QStringLiteral("Analyze Disk"), barWidget);
    analyzeDiskButton_->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: #2563eb; border-color: #3b82f6; color: white; font-weight: 600; }"
        "QPushButton:hover { background-color: #1d4ed8; }"
        "QPushButton:disabled { background-color: #1e293b; color: #64748b; border-color: #334155; }"));
    connect(analyzeDiskButton_, &QPushButton::clicked, this, &MainWindow::onAnalyzeDiskClicked);

    browseDiskButton_ = new QPushButton(QStringLiteral("Scan Folder..."), barWidget);
    connect(browseDiskButton_, &QPushButton::clicked, this, &MainWindow::onBrowseDiskClicked);

    hashDuplicatesCheck_ = new QCheckBox(QStringLiteral("Detect Duplicates (SHA-256)"), barWidget);
    hashDuplicatesCheck_->setChecked(false);

    scanProgressBar_ = new QProgressBar(barWidget);
    scanProgressBar_->setMaximumWidth(150);
    scanProgressBar_->setRange(0, 0);
    scanProgressBar_->setVisible(false);

    layout->addWidget(new QLabel(QStringLiteral("Process:"), barWidget));
    layout->addWidget(searchEdit_);
    layout->addWidget(processCombo_, 1);
    layout->addWidget(refreshButton_);
    layout->addWidget(analyzeDiskButton_);
    layout->addWidget(browseDiskButton_);
    layout->addWidget(hashDuplicatesCheck_);
    layout->addWidget(scanProgressBar_);

    toolbar->addWidget(barWidget);
    addToolBar(Qt::TopToolBarArea, toolbar);
}

QWidget* MainWindow::createDiskAnalysisTab() {
    auto* container = new QWidget(tabWidget_);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(8, 8, 8, 8);

    auto* mainSplitter = new QSplitter(Qt::Vertical, container);

    // Top half: Directory tree + Treemap
    auto* topSplitter = new QSplitter(Qt::Horizontal, mainSplitter);

    diskTreeModel_ = new DiskTreeModel(this);
    diskTreeView_ = new QTreeView(topSplitter);
    diskTreeView_->setModel(diskTreeModel_);
    diskTreeView_->setAlternatingRowColors(true);
    diskTreeView_->setUniformRowHeights(true);
    diskTreeView_->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    treemapWidget_ = new SquarifiedTreemapWidget(topSplitter);

    topSplitter->addWidget(diskTreeView_);
    topSplitter->addWidget(treemapWidget_);
    topSplitter->setStretchFactor(0, 1);
    topSplitter->setStretchFactor(1, 1);

    // Bottom half: Pie chart + Bar chart + Largest/Duplicates sub-tabs
    auto* bottomSplitter = new QSplitter(Qt::Horizontal, mainSplitter);

    pieChartWidget_ = new PieChartWidget(bottomSplitter);
    extBarChartWidget_ = new BarChartWidget(QStringLiteral("Top Extensions by Size (MB)"), bottomSplitter);

    auto* tablesTabs = new QTabWidget(bottomSplitter);

    largestFilesTable_ = new QTableWidget(0, 3, tablesTabs);
    largestFilesTable_->setHorizontalHeaderLabels({
        QStringLiteral("File Path"), QStringLiteral("Size"), QStringLiteral("MIME Type")
    });
    largestFilesTable_->verticalHeader()->setVisible(false);
    largestFilesTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    largestFilesTable_->setAlternatingRowColors(true);
    largestFilesTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tablesTabs->addTab(largestFilesTable_, QStringLiteral("Largest Files"));

    duplicatesTable_ = new QTableWidget(0, 3, tablesTabs);
    duplicatesTable_->setHorizontalHeaderLabels({
        QStringLiteral("Group"), QStringLiteral("File Path"), QStringLiteral("Size")
    });
    duplicatesTable_->verticalHeader()->setVisible(false);
    duplicatesTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    duplicatesTable_->setAlternatingRowColors(true);
    duplicatesTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tablesTabs->addTab(duplicatesTable_, QStringLiteral("Duplicate Files"));

    bottomSplitter->addWidget(pieChartWidget_);
    bottomSplitter->addWidget(extBarChartWidget_);
    bottomSplitter->addWidget(tablesTabs);
    bottomSplitter->setStretchFactor(0, 1);
    bottomSplitter->setStretchFactor(1, 1);
    bottomSplitter->setStretchFactor(2, 2);

    mainSplitter->addWidget(topSplitter);
    mainSplitter->addWidget(bottomSplitter);
    mainSplitter->setStretchFactor(0, 3);
    mainSplitter->setStretchFactor(1, 2);

    layout->addWidget(mainSplitter);
    return container;
}

QWidget* MainWindow::createProcessTab() {
    auto* container = new QWidget(tabWidget_);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(8, 8, 8, 8);

    auto* splitter = new QSplitter(Qt::Vertical, container);

    processTreeWidget_ = new ProcessTreeWidget(splitter);

    processTableModel_ = new ProcessTableModel(this);
    processProxyModel_ = new QSortFilterProxyModel(this);
    processProxyModel_->setSourceModel(processTableModel_);
    processProxyModel_->setSortRole(Qt::UserRole);
    processProxyModel_->setFilterCaseSensitivity(Qt::CaseInsensitive);
    processProxyModel_->setFilterKeyColumn(ProcessTableModel::ColName);

    processTableView_ = new QTableView(splitter);
    processTableView_->setModel(processProxyModel_);
    processTableView_->setSortingEnabled(true);
    processTableView_->setAlternatingRowColors(true);
    processTableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    processTableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    processTableView_->verticalHeader()->setVisible(false);
    processTableView_->horizontalHeader()->setSectionResizeMode(ProcessTableModel::ColName, QHeaderView::Stretch);
    processTableView_->sortByColumn(ProcessTableModel::ColRam, Qt::DescendingOrder);

    splitter->addWidget(processTreeWidget_);
    splitter->addWidget(processTableView_);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);

    layout->addWidget(splitter);
    return container;
}

void MainWindow::refreshProcessList() {
    allProcesses_ = processMonitor_.snapshot();
    currentRoots_ = seeitall::core::ProcessTree::buildTree(allProcesses_);

    processTableModel_->setProcesses(allProcesses_);
    comparisonWidget_->setAvailableProcesses(allProcesses_);
    populateProcessCombo();

    if (selectedPid_ == 0 && processCombo_->count() > 0) {
        selectProcess(processCombo_->currentData().toUInt());
    }
}

void MainWindow::populateProcessCombo() {
    const QString filter = searchEdit_->text().trimmed();
    std::vector<seeitall::core::ProcessInfo> filtered;
    filtered.reserve(allProcesses_.size());

    for (const auto& proc : allProcesses_) {
        if (filter.isEmpty()) {
            filtered.push_back(proc);
            continue;
        }
        const QString name = QString::fromStdString(proc.name);
        const QString pidStr = QString::number(proc.pid);
        if (name.contains(filter, Qt::CaseInsensitive) || pidStr.contains(filter)) {
            filtered.push_back(proc);
        }
    }

    std::sort(filtered.begin(), filtered.end(), [](const auto& a, const auto& b) {
        return a.workingSetBytes > b.workingSetBytes;
    });

    processCombo_->blockSignals(true);
    processCombo_->clear();

    int restoreIdx = 0;
    for (size_t i = 0; i < filtered.size(); ++i) {
        const auto& p = filtered[i];
        const QString itemText = QStringLiteral("%1 (PID %2) — %3")
                                     .arg(QString::fromStdString(p.name))
                                     .arg(p.pid)
                                     .arg(formatBytes(p.workingSetBytes));
        processCombo_->addItem(itemText, QVariant::fromValue(p.pid));
        if (p.pid == selectedPid_ && selectedPid_ != 0) {
            restoreIdx = static_cast<int>(i);
        }
    }

    if (processCombo_->count() > 0) {
        processCombo_->setCurrentIndex(restoreIdx);
    }
    processCombo_->blockSignals(false);
}

void MainWindow::onSearchTextChanged(const QString& text) {
    populateProcessCombo();
    if (processProxyModel_) {
        processProxyModel_->setFilterFixedString(text);
    }
}

void MainWindow::onProcessSelected(int comboIndex) {
    if (comboIndex < 0) {
        return;
    }
    const uint32_t pid = processCombo_->itemData(comboIndex).toUInt();
    if (pid != 0 && pid != selectedPid_) {
        selectProcess(pid);
    }
}

void MainWindow::selectProcess(uint32_t pid) {
    selectedPid_ = pid;
    resourceCollector_.stop();

    std::optional<seeitall::core::ProcessInfo> procOpt = processMonitor_.snapshotProcess(pid);
    if (!procOpt) {
        for (const auto& p : allProcesses_) {
            if (p.pid == pid) {
                procOpt = p;
                break;
            }
        }
    }

    if (!procOpt) {
        return;
    }

    selectedIdentity_ = appResolver_.resolve(pid, procOpt->exePath);
    dashboardWidget_->setApplication(selectedIdentity_, *procOpt);

    const std::string& dir = selectedIdentity_.installDirectory;
    auto cacheIt = diskCache_.find(dir);
    if (!dir.empty() && cacheIt != diskCache_.end()) {
        applyDiskSummary(cacheIt->second);
    } else {
        dashboardWidget_->clearDiskMetrics();
    }

    resourceCollector_.start(pid, std::chrono::milliseconds(1000));
    onPollTimerTick();
}

void MainWindow::onPollTimerTick() {
    // 1. Check async disk scan completion
    if (diskScanInProgress_ && diskScanFuture_.valid()) {
        if (diskScanFuture_.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
            try {
                seeitall::core::DiskScanSummary summary = diskScanFuture_.get();
                if (!summary.rootPath.empty()) {
                    diskCache_[summary.rootPath] = summary;
                }
                applyDiskSummary(summary);
                statusBar()->showMessage(
                    QStringLiteral("Disk scan complete: %1 files (%2)")
                        .arg(summary.totalFiles)
                        .arg(formatBytes(summary.totalSizeBytes)),
                    6000);
            } catch (const std::exception& ex) {
                QMessageBox::warning(this, QStringLiteral("Disk Scan Error"),
                                     QString::fromUtf8(ex.what()));
            }
            diskScanInProgress_ = false;
            scanProgressBar_->setVisible(false);
            analyzeDiskButton_->setEnabled(true);
            browseDiskButton_->setEnabled(true);
        }
    }

    // 2. Refresh live process snapshot & collector metrics
    allProcesses_ = processMonitor_.snapshot();
    currentRoots_ = seeitall::core::ProcessTree::buildTree(allProcesses_);
    processTableModel_->setProcesses(allProcesses_);

    if (selectedPid_ == 0) {
        return;
    }

    std::optional<seeitall::core::ProcessNode> subtree = resourceCollector_.latestTree();
    if (!subtree) {
        subtree = seeitall::core::ProcessTree::findSubtree(currentRoots_, selectedPid_);
    }

    if (subtree) {
        uint32_t activeCount = countTreeNodes(*subtree);
        seeitall::core::ProcessInfo aggregated = subtree->info;
        aggregated.workingSetBytes = subtree->totalWorkingSetBytes;
        aggregated.cpuPercent = subtree->totalCpuPercent;
        aggregated.threadCount = subtree->totalThreads;
        dashboardWidget_->updateProcessMetrics(aggregated, activeCount);
        processTreeWidget_->setSubtree(*subtree);
    } else {
        auto singleOpt = processMonitor_.snapshotProcess(selectedPid_);
        if (singleOpt) {
            dashboardWidget_->updateProcessMetrics(*singleOpt, 1);
        }
        processTreeWidget_->setProcessTree(currentRoots_);
    }

    dashboardWidget_->updateTimeSeries(resourceCollector_.getHistory());
    dashboardWidget_->updateCorrelationEvents(resourceCollector_.getCorrelationEvents());
}

void MainWindow::onAnalyzeDiskClicked() {
    if (diskScanInProgress_) {
        return;
    }

    std::string targetDir = selectedIdentity_.installDirectory;
    if (targetDir.empty() && !selectedIdentity_.exePath.empty()) {
        targetDir = std::filesystem::path(selectedIdentity_.exePath).parent_path().string();
    }

    if (targetDir.empty()) {
        onBrowseDiskClicked();
        return;
    }

    seeitall::core::DiskScanOptions options;
    options.detectMagicBytes = true;
    options.computeHashesForDuplicates = hashDuplicatesCheck_->isChecked();
    options.topLargestCount = 25;

    diskScanInProgress_ = true;
    analyzeDiskButton_->setEnabled(false);
    browseDiskButton_->setEnabled(false);
    scanProgressBar_->setVisible(true);
    statusBar()->showMessage(QStringLiteral("Scanning %1...").arg(QString::fromStdString(targetDir)));

    QPointer<MainWindow> self(this);
    auto progressCb = [self](uint64_t filesScanned, uint64_t bytesScanned) {
        if (!self) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, filesScanned, bytesScanned]() {
                if (self && self->diskScanInProgress_) {
                    self->statusBar()->showMessage(
                        QStringLiteral("Scanning... %1 files (%2)")
                            .arg(filesScanned)
                            .arg(formatBytes(bytesScanned)));
                }
            },
            Qt::QueuedConnection);
    };

    diskScanFuture_ = diskAnalyzer_.scanDirectoryAsync(
        std::filesystem::path(targetDir), options, std::move(progressCb));
}

void MainWindow::onBrowseDiskClicked() {
    if (diskScanInProgress_) {
        return;
    }
    const QString initialDir = selectedIdentity_.installDirectory.empty()
        ? QDir::homePath()
        : QString::fromStdString(selectedIdentity_.installDirectory);

    const QString chosen = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Select Directory to Analyze"), initialDir);
    if (chosen.isEmpty()) {
        return;
    }

    selectedIdentity_.installDirectory = chosen.toStdString();
    onAnalyzeDiskClicked();
}

void MainWindow::applyDiskSummary(const seeitall::core::DiskScanSummary& summary) {
    dashboardWidget_->updateDiskMetrics(summary);
    diskTreeModel_->setSummary(summary);
    diskTreeView_->expandToDepth(1);
    treemapWidget_->setFromDiskSummary(summary, 40);
    pieChartWidget_->setFromExtensionMap(summary.sizeByExtension, 8);

    // Top extensions bar chart
    std::vector<std::pair<QString, uint64_t>> extList;
    extList.reserve(summary.sizeByExtension.size());
    for (const auto& [ext, bytes] : summary.sizeByExtension) {
        if (bytes > 0) {
            extList.emplace_back(QString::fromStdString(ext.empty() ? "(none)" : ext), bytes);
        }
    }
    std::sort(extList.begin(), extList.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    QStringList barLabels;
    QVector<double> barValues;
    const size_t maxBars = std::min<size_t>(extList.size(), 10);
    constexpr double kBytesPerMb = 1024.0 * 1024.0;
    for (size_t i = 0; i < maxBars; ++i) {
        barLabels.append(extList[i].first);
        barValues.append(static_cast<double>(extList[i].second) / kBytesPerMb);
    }
    extBarChartWidget_->setData(barLabels, barValues, QStringLiteral("Size (MB)"));

    // Largest files table
    largestFilesTable_->setRowCount(static_cast<int>(summary.largestFiles.size()));
    for (size_t i = 0; i < summary.largestFiles.size(); ++i) {
        const auto& f = summary.largestFiles[i];
        const int row = static_cast<int>(i);
        largestFilesTable_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(f.path)));
        auto* sizeItem = new QTableWidgetItem(formatBytes(f.sizeBytes));
        sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        largestFilesTable_->setItem(row, 1, sizeItem);
        largestFilesTable_->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(f.mimeType)));
    }

    // Duplicate groups table
    duplicatesTable_->setRowCount(0);
    int dupRow = 0;
    for (size_t g = 0; g < summary.duplicateGroups.size(); ++g) {
        for (const auto& entry : summary.duplicateGroups[g]) {
            duplicatesTable_->insertRow(dupRow);
            duplicatesTable_->setItem(dupRow, 0, new QTableWidgetItem(QStringLiteral("#%1").arg(g + 1)));
            duplicatesTable_->setItem(dupRow, 1, new QTableWidgetItem(QString::fromStdString(entry.path)));
            auto* sizeItem = new QTableWidgetItem(formatBytes(entry.sizeBytes));
            sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            duplicatesTable_->setItem(dupRow, 2, sizeItem);
            ++dupRow;
        }
    }
}

void MainWindow::onComparisonRequested(uint32_t pidA, uint32_t pidB) {
    auto buildMetrics = [&](uint32_t pid) -> ComparisonWidget::AppMetrics {
        ComparisonWidget::AppMetrics m;
        if (auto p = processMonitor_.snapshotProcess(pid)) {
            m.process = *p;
        } else {
            for (const auto& proc : allProcesses_) {
                if (proc.pid == pid) {
                    m.process = proc;
                    break;
                }
            }
        }
        m.identity = appResolver_.resolve(pid, m.process.exePath);
        if (auto sub = seeitall::core::ProcessTree::findSubtree(currentRoots_, pid)) {
            m.processCount = countTreeNodes(*sub);
            m.totalRamBytes = sub->totalWorkingSetBytes;
            m.totalCpuPercent = sub->totalCpuPercent;
        } else {
            m.processCount = 1;
            m.totalRamBytes = m.process.workingSetBytes;
            m.totalCpuPercent = m.process.cpuPercent;
        }
        auto it = diskCache_.find(m.identity.installDirectory);
        if (it != diskCache_.end()) {
            m.diskFootprintBytes = it->second.totalSizeBytes;
        }
        return m;
    };

    comparisonWidget_->setComparisonMetrics(buildMetrics(pidA), buildMetrics(pidB));
}

uint32_t MainWindow::countTreeNodes(const seeitall::core::ProcessNode& node) {
    uint32_t total = 1;
    for (const auto& child : node.children) {
        total += countTreeNodes(child);
    }
    return total;
}

} // namespace seeitall::gui
