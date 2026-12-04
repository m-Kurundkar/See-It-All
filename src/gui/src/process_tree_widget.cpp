#include "gui/process_tree_widget.hpp"
#include "gui/format_utils.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>

namespace seeitall::gui {

ProcessTreeWidget::ProcessTreeWidget(QWidget* parent)
    : QWidget(parent)
    , summaryLabel_(new QLabel(QStringLiteral("No process tree loaded"), this))
    , treeView_(new QTreeView(this))
    , model_(new QStandardItemModel(this)) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    summaryLabel_->setStyleSheet(QStringLiteral("color: #cbd5e1; font-weight: 600;"));
    layout->addWidget(summaryLabel_);

    model_->setHorizontalHeaderLabels({
        QStringLiteral("Process Name"),
        QStringLiteral("PID"),
        QStringLiteral("Self RAM"),
        QStringLiteral("Total Subtree RAM"),
        QStringLiteral("Self CPU %"),
        QStringLiteral("Total CPU %"),
        QStringLiteral("Threads"),
        QStringLiteral("Total Threads")
    });

    treeView_->setModel(model_);
    treeView_->setAlternatingRowColors(true);
    treeView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    treeView_->setUniformRowHeights(true);
    treeView_->header()->setStretchLastSection(false);
    treeView_->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    layout->addWidget(treeView_, 1);
}

void ProcessTreeWidget::setProcessTree(const std::vector<seeitall::core::ProcessNode>& roots) {
    model_->removeRows(0, model_->rowCount());

    uint64_t totalRam = 0;
    double totalCpu = 0.0;
    uint32_t totalProcs = 0;

    for (const auto& root : roots) {
        appendNode(model_->invisibleRootItem(), root);
        totalRam += root.totalWorkingSetBytes;
        totalCpu += root.totalCpuPercent;
        totalProcs += countNodes(root);
    }

    summaryLabel_->setText(
        QStringLiteral("Processes: %1 | Aggregate RAM: %2 | Aggregate CPU: %3%")
            .arg(totalProcs)
            .arg(formatBytes(totalRam))
            .arg(totalCpu, 0, 'f', 1));
    treeView_->expandToDepth(1);
}

void ProcessTreeWidget::setSubtree(const seeitall::core::ProcessNode& root) {
    setProcessTree(std::vector<seeitall::core::ProcessNode>{root});
    treeView_->expandAll();
}

void ProcessTreeWidget::clear() {
    model_->removeRows(0, model_->rowCount());
    summaryLabel_->setText(QStringLiteral("No process tree loaded"));
}

QList<QStandardItem*> ProcessTreeWidget::createRow(const seeitall::core::ProcessNode& node) const {
    auto* nameItem = new QStandardItem(QString::fromStdString(node.info.name));
    if (!node.info.exePath.empty()) {
        nameItem->setToolTip(QString::fromStdString(node.info.exePath));
    }

    auto* pidItem = new QStandardItem(QString::number(node.info.pid));
    pidItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto* selfRamItem = new QStandardItem(formatBytes(node.info.workingSetBytes));
    selfRamItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto* totalRamItem = new QStandardItem(formatBytes(node.totalWorkingSetBytes));
    totalRamItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto* selfCpuItem = new QStandardItem(QStringLiteral("%1%").arg(node.info.cpuPercent, 0, 'f', 1));
    selfCpuItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto* totalCpuItem = new QStandardItem(QStringLiteral("%1%").arg(node.totalCpuPercent, 0, 'f', 1));
    totalCpuItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto* threadsItem = new QStandardItem(QString::number(node.info.threadCount));
    threadsItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto* totalThreadsItem = new QStandardItem(QString::number(node.totalThreads));
    totalThreadsItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    return {
        nameItem, pidItem, selfRamItem, totalRamItem,
        selfCpuItem, totalCpuItem, threadsItem, totalThreadsItem
    };
}

void ProcessTreeWidget::appendNode(QStandardItem* parentItem, const seeitall::core::ProcessNode& node) const {
    QList<QStandardItem*> row = createRow(node);
    parentItem->appendRow(row);
    QStandardItem* currentItem = row.first();
    for (const auto& child : node.children) {
        appendNode(currentItem, child);
    }
}

uint32_t ProcessTreeWidget::countNodes(const seeitall::core::ProcessNode& node) {
    uint32_t count = 1;
    for (const auto& child : node.children) {
        count += countNodes(child);
    }
    return count;
}

} // namespace seeitall::gui
