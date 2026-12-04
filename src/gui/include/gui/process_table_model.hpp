#pragma once

#include "core/types.hpp"

#include <QAbstractTableModel>

#include <optional>
#include <vector>

namespace seeitall::gui {

/// Table model exposing a snapshot of running processes.
class ProcessTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column {
        ColPid = 0,
        ColName,
        ColRam,
        ColPrivateRam,
        ColCpu,
        ColThreads,
        ColHandles,
        ColDiskIo,
        ColCount
    };

    explicit ProcessTableModel(QObject* parent = nullptr);

    void setProcesses(std::vector<seeitall::core::ProcessInfo> processes);
    std::optional<seeitall::core::ProcessInfo> processAt(int row) const;
    const std::vector<seeitall::core::ProcessInfo>& processes() const noexcept;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    std::vector<seeitall::core::ProcessInfo> processes_;
};

} // namespace seeitall::gui
