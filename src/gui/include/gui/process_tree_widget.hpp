#pragma once

#include "core/types.hpp"

#include <QWidget>

#include <vector>

class QLabel;
class QStandardItem;
class QStandardItemModel;
class QTreeView;

namespace seeitall::gui {

/// Displays the hierarchical ProcessNode tree with self and subtree aggregate totals.
class ProcessTreeWidget : public QWidget {
    Q_OBJECT

public:
    explicit ProcessTreeWidget(QWidget* parent = nullptr);

    void setProcessTree(const std::vector<seeitall::core::ProcessNode>& roots);
    void setSubtree(const seeitall::core::ProcessNode& root);
    void clear();

private:
    QList<QStandardItem*> createRow(const seeitall::core::ProcessNode& node) const;
    void appendNode(QStandardItem* parentItem, const seeitall::core::ProcessNode& node) const;
    static uint32_t countNodes(const seeitall::core::ProcessNode& node);

    QLabel* summaryLabel_ = nullptr;
    QTreeView* treeView_ = nullptr;
    QStandardItemModel* model_ = nullptr;
};

} // namespace seeitall::gui
