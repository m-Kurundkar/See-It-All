#include "core/process_tree.hpp"

#include <unordered_map>
#include <unordered_set>

namespace seeitall::core {
namespace {

/// Recursively builds a ProcessNode and aggregates subtree resource totals.
ProcessNode buildNodeRecursive(
    size_t idx,
    const std::vector<ProcessInfo>& processes,
    const std::unordered_map<uint32_t, std::vector<size_t>>& childrenByParent,
    std::unordered_set<size_t>& visited) {
    visited.insert(idx);

    ProcessNode node;
    node.info = processes[idx];
    node.totalWorkingSetBytes = node.info.workingSetBytes;
    node.totalCpuPercent = node.info.cpuPercent;
    node.totalThreads = node.info.threadCount;

    auto it = childrenByParent.find(node.info.pid);
    if (it != childrenByParent.end()) {
        node.children.reserve(it->second.size());
        for (size_t childIdx : it->second) {
            if (visited.find(childIdx) != visited.end()) {
                continue;
            }
            ProcessNode childNode =
                buildNodeRecursive(childIdx, processes, childrenByParent, visited);
            node.totalWorkingSetBytes += childNode.totalWorkingSetBytes;
            node.totalCpuPercent += childNode.totalCpuPercent;
            node.totalThreads += childNode.totalThreads;
            node.children.push_back(std::move(childNode));
        }
    }

    return node;
}

std::optional<ProcessNode> findInNode(const ProcessNode& node, uint32_t rootPid) {
    if (node.info.pid == rootPid) {
        return node;
    }
    for (const auto& child : node.children) {
        if (auto found = findInNode(child, rootPid)) {
            return found;
        }
    }
    return std::nullopt;
}

} // namespace

std::vector<ProcessNode> ProcessTree::buildTree(const std::vector<ProcessInfo>& processes) {
    std::vector<ProcessNode> roots;
    if (processes.empty()) {
        return roots;
    }

    std::unordered_map<uint32_t, size_t> indexByPid;
    indexByPid.reserve(processes.size());
    for (size_t i = 0; i < processes.size(); ++i) {
        indexByPid.emplace(processes[i].pid, i);
    }

    std::unordered_map<uint32_t, std::vector<size_t>> childrenByParent;
    std::vector<size_t> rootIndices;

    for (size_t i = 0; i < processes.size(); ++i) {
        const auto& proc = processes[i];
        bool isRoot = false;

        if (proc.parentPid == 0 || proc.parentPid == proc.pid) {
            isRoot = true;
        } else {
            auto parentIt = indexByPid.find(proc.parentPid);
            if (parentIt == indexByPid.end()) {
                isRoot = true;
            } else {
                const auto& parent = processes[parentIt->second];
                // PID reuse guard: a child cannot legitimately start before its parent.
                if (proc.startTime > 0 && parent.startTime > 0 &&
                    proc.startTime < parent.startTime) {
                    isRoot = true;
                }
            }
        }

        if (isRoot) {
            rootIndices.push_back(i);
        } else {
            childrenByParent[proc.parentPid].push_back(i);
        }
    }

    std::unordered_set<size_t> visited;
    visited.reserve(processes.size());
    roots.reserve(rootIndices.size());

    for (size_t rootIdx : rootIndices) {
        if (visited.find(rootIdx) == visited.end()) {
            roots.push_back(
                buildNodeRecursive(rootIdx, processes, childrenByParent, visited));
        }
    }

    // Any remaining unvisited nodes (e.g., from a parent cycle) become orphan roots.
    for (size_t i = 0; i < processes.size(); ++i) {
        if (visited.find(i) == visited.end()) {
            roots.push_back(buildNodeRecursive(i, processes, childrenByParent, visited));
        }
    }

    return roots;
}

std::optional<ProcessNode> ProcessTree::findSubtree(const std::vector<ProcessNode>& roots,
                                                    uint32_t rootPid) {
    for (const auto& root : roots) {
        if (auto found = findInNode(root, rootPid)) {
            return found;
        }
    }
    return std::nullopt;
}

} // namespace seeitall::core
