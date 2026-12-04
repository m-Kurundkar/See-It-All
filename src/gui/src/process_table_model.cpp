#include "gui/process_table_model.hpp"
#include "gui/format_utils.hpp"

#include <utility>

namespace seeitall::gui {

ProcessTableModel::ProcessTableModel(QObject* parent)
    : QAbstractTableModel(parent) {}

void ProcessTableModel::setProcesses(std::vector<seeitall::core::ProcessInfo> processes) {
    beginResetModel();
    processes_ = std::move(processes);
    endResetModel();
}

std::optional<seeitall::core::ProcessInfo> ProcessTableModel::processAt(int row) const {
    if (row < 0 || static_cast<size_t>(row) >= processes_.size()) {
        return std::nullopt;
    }
    return processes_[static_cast<size_t>(row)];
}

const std::vector<seeitall::core::ProcessInfo>& ProcessTableModel::processes() const noexcept {
    return processes_;
}

int ProcessTableModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(processes_.size());
}

int ProcessTableModel::columnCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return ColCount;
}

QVariant ProcessTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || static_cast<size_t>(index.row()) >= processes_.size()) {
        return {};
    }

    const auto& proc = processes_[static_cast<size_t>(index.row())];
    const uint64_t totalDiskIo = proc.diskReadBytes + proc.diskWriteBytes;

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColPid:
            return QVariant::fromValue(proc.pid);
        case ColName:
            return QString::fromStdString(proc.name);
        case ColRam:
            return formatBytes(proc.workingSetBytes);
        case ColPrivateRam:
            return formatBytes(proc.privateBytes);
        case ColCpu:
            return QStringLiteral("%1%").arg(proc.cpuPercent, 0, 'f', 1);
        case ColThreads:
            return QVariant::fromValue(proc.threadCount);
        case ColHandles:
            return QVariant::fromValue(proc.handleCount);
        case ColDiskIo:
            return formatBytes(totalDiskIo);
        default:
            return {};
        }
    }

    if (role == Qt::UserRole) {
        switch (index.column()) {
        case ColPid:
            return QVariant::fromValue(proc.pid);
        case ColName:
            return QString::fromStdString(proc.name).toLower();
        case ColRam:
            return QVariant::fromValue(static_cast<qulonglong>(proc.workingSetBytes));
        case ColPrivateRam:
            return QVariant::fromValue(static_cast<qulonglong>(proc.privateBytes));
        case ColCpu:
            return proc.cpuPercent;
        case ColThreads:
            return QVariant::fromValue(proc.threadCount);
        case ColHandles:
            return QVariant::fromValue(proc.handleCount);
        case ColDiskIo:
            return QVariant::fromValue(static_cast<qulonglong>(totalDiskIo));
        default:
            return {};
        }
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == ColName) {
            return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
    }

    if (role == Qt::ToolTipRole && !proc.exePath.empty()) {
        return QString::fromStdString(proc.exePath);
    }

    return {};
}

QVariant ProcessTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }

    switch (section) {
    case ColPid:
        return QStringLiteral("PID");
    case ColName:
        return QStringLiteral("Name");
    case ColRam:
        return QStringLiteral("RAM");
    case ColPrivateRam:
        return QStringLiteral("Private RAM");
    case ColCpu:
        return QStringLiteral("CPU %");
    case ColThreads:
        return QStringLiteral("Threads");
    case ColHandles:
        return QStringLiteral("Handles");
    case ColDiskIo:
        return QStringLiteral("Disk I/O");
    default:
        return {};
    }
}

} // namespace seeitall::gui
