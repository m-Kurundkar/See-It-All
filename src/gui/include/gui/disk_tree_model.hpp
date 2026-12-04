#pragma once

#include "core/types.hpp"

#include <QAbstractItemModel>

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace seeitall::gui {

/// Hierarchical tree model representing a scanned directory and its files.
class DiskTreeModel : public QAbstractItemModel {
    Q_OBJECT

public:
    enum Column {
        ColName = 0,
        ColSize,
        ColExtension,
        ColMimeType,
        ColPercent,
        ColCount
    };

    explicit DiskTreeModel(QObject* parent = nullptr);
    ~DiskTreeModel() override;

    void setSummary(const seeitall::core::DiskScanSummary& summary);
    void clear();

    QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex& child) const override;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    struct TreeNode {
        QString name;
        QString fullPath;
        uint64_t sizeBytes = 0;
        QString extension;
        QString mimeType;
        bool isDirectory = false;
        TreeNode* parent = nullptr;
        std::vector<std::unique_ptr<TreeNode>> children;
        std::unordered_map<QString, TreeNode*> dirLookup;
    };

    static void finalizeNode(TreeNode* node);
    TreeNode* nodeFromIndex(const QModelIndex& index) const;

    std::unique_ptr<TreeNode> root_;
    uint64_t totalSizeBytes_ = 0;
};

} // namespace seeitall::gui
