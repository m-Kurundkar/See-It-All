#include "gui/disk_tree_model.hpp"
#include "gui/format_utils.hpp"

#include <QApplication>
#include <QFileIconProvider>
#include <QStyle>

#include <algorithm>
#include <filesystem>

namespace seeitall::gui {

DiskTreeModel::DiskTreeModel(QObject* parent)
    : QAbstractItemModel(parent)
    , root_(std::make_unique<TreeNode>()) {
    root_->isDirectory = true;
}

DiskTreeModel::~DiskTreeModel() = default;

void DiskTreeModel::clear() {
    beginResetModel();
    root_ = std::make_unique<TreeNode>();
    root_->isDirectory = true;
    totalSizeBytes_ = 0;
    endResetModel();
}

void DiskTreeModel::setSummary(const seeitall::core::DiskScanSummary& summary) {
    beginResetModel();

    root_ = std::make_unique<TreeNode>();
    root_->isDirectory = true;
    root_->fullPath = QString::fromStdString(summary.rootPath);
    totalSizeBytes_ = summary.totalSizeBytes;

    const std::filesystem::path rootFsPath(summary.rootPath);
    const std::string rootNameStr = rootFsPath.filename().string();
    root_->name = rootNameStr.empty()
        ? QString::fromStdString(summary.rootPath)
        : QString::fromStdString(rootNameStr);

    auto displayRoot = std::make_unique<TreeNode>();
    displayRoot->name = root_->name;
    displayRoot->fullPath = root_->fullPath;
    displayRoot->isDirectory = true;
    displayRoot->parent = root_.get();
    TreeNode* topNode = displayRoot.get();
    root_->children.push_back(std::move(displayRoot));

    for (const auto& entry : summary.allEntries) {
        std::filesystem::path entryPath(entry.path);
        std::error_code ec;
        std::filesystem::path relPath = std::filesystem::relative(entryPath, rootFsPath, ec);
        if (ec || relPath.empty() || relPath == ".") {
            continue;
        }

        std::vector<QString> parts;
        for (const auto& part : relPath) {
            const std::string partStr = part.string();
            if (!partStr.empty() && partStr != "." && partStr != "..") {
                parts.push_back(QString::fromStdString(partStr));
            }
        }
        if (parts.empty()) {
            continue;
        }

        TreeNode* current = topNode;
        for (size_t i = 0; i + 1 < parts.size(); ++i) {
            const QString& dirName = parts[i];
            auto it = current->dirLookup.find(dirName);
            if (it != current->dirLookup.end()) {
                current = it->second;
            } else {
                auto dirNode = std::make_unique<TreeNode>();
                dirNode->name = dirName;
                dirNode->isDirectory = true;
                dirNode->parent = current;
                TreeNode* ptr = dirNode.get();
                current->dirLookup.emplace(dirName, ptr);
                current->children.push_back(std::move(dirNode));
                current = ptr;
            }
        }

        const QString& leafName = parts.back();
        if (entry.isDirectory) {
            auto it = current->dirLookup.find(leafName);
            if (it == current->dirLookup.end()) {
                auto dirNode = std::make_unique<TreeNode>();
                dirNode->name = leafName;
                dirNode->fullPath = QString::fromStdString(entry.path);
                dirNode->sizeBytes = entry.sizeBytes;
                dirNode->isDirectory = true;
                dirNode->parent = current;
                current->dirLookup.emplace(leafName, dirNode.get());
                current->children.push_back(std::move(dirNode));
            } else {
                it->second->fullPath = QString::fromStdString(entry.path);
                it->second->sizeBytes = std::max(it->second->sizeBytes, entry.sizeBytes);
            }
        } else {
            auto fileNode = std::make_unique<TreeNode>();
            fileNode->name = leafName;
            fileNode->fullPath = QString::fromStdString(entry.path);
            fileNode->sizeBytes = entry.sizeBytes;
            fileNode->extension = QString::fromStdString(entry.extension);
            fileNode->mimeType = QString::fromStdString(entry.mimeType);
            fileNode->isDirectory = false;
            fileNode->parent = current;
            current->children.push_back(std::move(fileNode));
        }
    }

    finalizeNode(topNode);
    if (totalSizeBytes_ == 0) {
        totalSizeBytes_ = topNode->sizeBytes;
    } else {
        topNode->sizeBytes = std::max(topNode->sizeBytes, totalSizeBytes_);
    }

    endResetModel();
}

void DiskTreeModel::finalizeNode(TreeNode* node) {
    if (!node) {
        return;
    }

    uint64_t childSum = 0;
    for (auto& child : node->children) {
        finalizeNode(child.get());
        childSum += child->sizeBytes;
    }

    if (node->isDirectory) {
        node->sizeBytes = std::max(node->sizeBytes, childSum);
    }

    std::sort(node->children.begin(), node->children.end(),
              [](const std::unique_ptr<TreeNode>& a, const std::unique_ptr<TreeNode>& b) {
                  if (a->sizeBytes != b->sizeBytes) {
                      return a->sizeBytes > b->sizeBytes;
                  }
                  return a->name.compare(b->name, Qt::CaseInsensitive) < 0;
              });

    // Lookup map is only needed during tree construction.
    node->dirLookup.clear();
}

DiskTreeModel::TreeNode* DiskTreeModel::nodeFromIndex(const QModelIndex& index) const {
    if (!index.isValid()) {
        return root_.get();
    }
    return static_cast<TreeNode*>(index.internalPointer());
}

QModelIndex DiskTreeModel::index(int row, int column, const QModelIndex& parent) const {
    if (!hasIndex(row, column, parent)) {
        return {};
    }

    TreeNode* parentNode = nodeFromIndex(parent);
    if (!parentNode || row < 0 || static_cast<size_t>(row) >= parentNode->children.size()) {
        return {};
    }

    return createIndex(row, column, parentNode->children[static_cast<size_t>(row)].get());
}

QModelIndex DiskTreeModel::parent(const QModelIndex& child) const {
    if (!child.isValid()) {
        return {};
    }

    auto* childNode = static_cast<TreeNode*>(child.internalPointer());
    TreeNode* parentNode = childNode ? childNode->parent : nullptr;
    if (!parentNode || parentNode == root_.get()) {
        return {};
    }

    TreeNode* grandParent = parentNode->parent;
    if (!grandParent) {
        return {};
    }

    for (size_t i = 0; i < grandParent->children.size(); ++i) {
        if (grandParent->children[i].get() == parentNode) {
            return createIndex(static_cast<int>(i), 0, parentNode);
        }
    }
    return {};
}

int DiskTreeModel::rowCount(const QModelIndex& parent) const {
    if (parent.column() > 0) {
        return 0;
    }
    TreeNode* parentNode = nodeFromIndex(parent);
    return parentNode ? static_cast<int>(parentNode->children.size()) : 0;
}

int DiskTreeModel::columnCount(const QModelIndex& /*parent*/) const {
    return ColCount;
}

QVariant DiskTreeModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid()) {
        return {};
    }

    const auto* node = static_cast<const TreeNode*>(index.internalPointer());
    if (!node) {
        return {};
    }

    const double percent = (totalSizeBytes_ > 0)
        ? (100.0 * static_cast<double>(node->sizeBytes) / static_cast<double>(totalSizeBytes_))
        : 0.0;

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColName:
            return node->name;
        case ColSize:
            return formatBytes(node->sizeBytes);
        case ColExtension:
            return node->isDirectory ? QStringLiteral("<dir>") : node->extension;
        case ColMimeType:
            return node->isDirectory ? QStringLiteral("inode/directory") : node->mimeType;
        case ColPercent:
            return QStringLiteral("%1%").arg(percent, 0, 'f', 1);
        default:
            return {};
        }
    }

    if (role == Qt::UserRole) {
        switch (index.column()) {
        case ColName:
            return node->name.toLower();
        case ColSize:
            return QVariant::fromValue(static_cast<qulonglong>(node->sizeBytes));
        case ColExtension:
            return node->extension;
        case ColMimeType:
            return node->mimeType;
        case ColPercent:
            return percent;
        default:
            return {};
        }
    }

    if (role == Qt::DecorationRole && index.column() == ColName) {
        if (QApplication::style()) {
            return QApplication::style()->standardIcon(
                node->isDirectory ? QStyle::SP_DirIcon : QStyle::SP_FileIcon);
        }
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == ColSize || index.column() == ColPercent) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    }

    if (role == Qt::ToolTipRole && !node->fullPath.isEmpty()) {
        return QStringLiteral("%1\nSize: %2 (%3%)")
            .arg(node->fullPath, formatBytes(node->sizeBytes))
            .arg(percent, 0, 'f', 2);
    }

    return {};
}

QVariant DiskTreeModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }

    switch (section) {
    case ColName:
        return QStringLiteral("Name");
    case ColSize:
        return QStringLiteral("Size");
    case ColExtension:
        return QStringLiteral("Extension");
    case ColMimeType:
        return QStringLiteral("MIME Type");
    case ColPercent:
        return QStringLiteral("% of Total");
    default:
        return {};
    }
}

} // namespace seeitall::gui
