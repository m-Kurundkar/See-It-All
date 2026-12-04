#include "core/app_resolver.hpp"
#include "core/process_monitor.hpp"
#include "core/process_tree.hpp"
#include "core/resource_collector.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

namespace seeitall::core::tests {

TEST(ProcessMonitorTest, SnapshotFindsCurrentProcess) {
    ProcessMonitor monitor;
    const uint32_t currentPid = GetCurrentProcessId();

    const auto processes = monitor.snapshot();
    ASSERT_FALSE(processes.empty());

    const auto it = std::find_if(
        processes.begin(), processes.end(), [currentPid](const ProcessInfo& p) {
            return p.pid == currentPid;
        });
    ASSERT_NE(it, processes.end());
    EXPECT_FALSE(it->name.empty());
    EXPECT_FALSE(it->exePath.empty());
    EXPECT_GT(it->workingSetBytes, 0ULL);
    EXPECT_GE(it->threadCount, 1U);
}

TEST(ProcessMonitorTest, SnapshotProcessSinglePid) {
    ProcessMonitor monitor;
    const uint32_t currentPid = GetCurrentProcessId();

    const auto info = monitor.snapshotProcess(currentPid);
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->pid, currentPid);
    EXPECT_FALSE(info->name.empty());
    EXPECT_GT(info->workingSetBytes, 0ULL);

    const auto missing = monitor.snapshotProcess(0xFFFFFFFEu);
    EXPECT_FALSE(missing.has_value());
}

TEST(ProcessTreeTest, AggregatesParentChildTotals) {
    ProcessInfo parent;
    parent.pid = 100;
    parent.parentPid = 1;
    parent.name = "parent.exe";
    parent.workingSetBytes = 1000;
    parent.cpuPercent = 1.5;
    parent.threadCount = 2;
    parent.startTime = 1000;

    ProcessInfo child1;
    child1.pid = 200;
    child1.parentPid = 100;
    child1.name = "child1.exe";
    child1.workingSetBytes = 2000;
    child1.cpuPercent = 2.5;
    child1.threadCount = 3;
    child1.startTime = 2000;

    ProcessInfo grandchild;
    grandchild.pid = 300;
    grandchild.parentPid = 200;
    grandchild.name = "grandchild.exe";
    grandchild.workingSetBytes = 500;
    grandchild.cpuPercent = 0.5;
    grandchild.threadCount = 1;
    grandchild.startTime = 3000;

    const auto roots = ProcessTree::buildTree({parent, child1, grandchild});
    ASSERT_EQ(roots.size(), 1U);
    EXPECT_EQ(roots[0].info.pid, 100U);
    EXPECT_EQ(roots[0].totalWorkingSetBytes, 3500ULL);
    EXPECT_DOUBLE_EQ(roots[0].totalCpuPercent, 4.5);
    EXPECT_EQ(roots[0].totalThreads, 6U);

    const auto sub = ProcessTree::findSubtree(roots, 200);
    ASSERT_TRUE(sub.has_value());
    EXPECT_EQ(sub->totalWorkingSetBytes, 2500ULL);
    EXPECT_DOUBLE_EQ(sub->totalCpuPercent, 3.0);
    EXPECT_EQ(sub->totalThreads, 4U);

    EXPECT_FALSE(ProcessTree::findSubtree(roots, 999).has_value());
}

TEST(ProcessTreeTest, PidReuseGuardTreatsOlderChildAsOrphanRoot) {
    ProcessInfo parent;
    parent.pid = 100;
    parent.parentPid = 0;
    parent.name = "new_parent.exe";
    parent.workingSetBytes = 1000;
    parent.threadCount = 1;
    parent.startTime = 5000; // Started AFTER child (PID reuse)

    ProcessInfo olderChild;
    olderChild.pid = 200;
    olderChild.parentPid = 100;
    olderChild.name = "orphan_child.exe";
    olderChild.workingSetBytes = 2000;
    olderChild.threadCount = 2;
    olderChild.startTime = 1000; // Started BEFORE parent

    const auto roots = ProcessTree::buildTree({parent, olderChild});
    ASSERT_EQ(roots.size(), 2U);

    const auto parentNode = ProcessTree::findSubtree(roots, 100);
    ASSERT_TRUE(parentNode.has_value());
    EXPECT_TRUE(parentNode->children.empty());
    EXPECT_EQ(parentNode->totalWorkingSetBytes, 1000ULL);

    const auto childNode = ProcessTree::findSubtree(roots, 200);
    ASSERT_TRUE(childNode.has_value());
    EXPECT_EQ(childNode->totalWorkingSetBytes, 2000ULL);
}

TEST(AppResolverTest, ResolvesCurrentProcessAndFallback) {
    AppResolver resolver;
    const auto currentIdentity = resolver.resolve(GetCurrentProcessId());
    EXPECT_FALSE(currentIdentity.exePath.empty());
    EXPECT_FALSE(currentIdentity.displayName.empty());
    EXPECT_FALSE(currentIdentity.source.empty());

    const auto fallback =
        resolver.resolve(0, "C:\\NonExistentDir\\CustomTool\\custom_tool.exe");
    EXPECT_EQ(fallback.source, "process");
    EXPECT_EQ(fallback.displayName, "custom_tool");
    EXPECT_EQ(fallback.installDirectory, "C:\\NonExistentDir\\CustomTool");
    EXPECT_EQ(fallback.exePath, "C:\\NonExistentDir\\CustomTool\\custom_tool.exe");
}

TEST(ResourceCollectorTest, CollectsSamplesForCurrentProcess) {
    ResourceCollector collector;
    EXPECT_FALSE(collector.isRunning());

    collector.start(GetCurrentProcessId(), std::chrono::milliseconds(50));
    EXPECT_TRUE(collector.isRunning());

    std::this_thread::sleep_for(std::chrono::milliseconds(180));
    collector.stop();
    EXPECT_FALSE(collector.isRunning());

    const auto history = collector.getHistory();
    EXPECT_FALSE(history.empty());
    EXPECT_EQ(history.front().pid, GetCurrentProcessId());
    EXPECT_GT(history.front().ramBytes, 0ULL);

    const auto tree = collector.latestTree();
    ASSERT_TRUE(tree.has_value());
    EXPECT_EQ(tree->info.pid, GetCurrentProcessId());
}

} // namespace seeitall::core::tests
