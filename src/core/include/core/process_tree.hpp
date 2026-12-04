#pragma once

#include "core/types.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace seeitall::core {

/// Builds and queries hierarchical process trees from flat process snapshots.
class ProcessTree {
public:
    /// Builds a forest of ProcessNode roots with aggregated subtree totals.
    /// Applies a PID-reuse guard: if child.startTime < parent.startTime (both > 0),
    /// the child is treated as an orphan root.
    static std::vector<ProcessNode> buildTree(const std::vector<ProcessInfo>& processes);

    /// Searches the forest for a subtree rooted at rootPid.
    static std::optional<ProcessNode> findSubtree(const std::vector<ProcessNode>& roots,
                                                  uint32_t rootPid);
};

} // namespace seeitall::core
