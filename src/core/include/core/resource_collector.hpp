#pragma once

#include "core/process_monitor.hpp"
#include "core/types.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace seeitall::core {

/// Periodically samples a target process and its child subtree, recording
/// resource history and correlated resource/child-activity events.
class ResourceCollector {
public:
    ResourceCollector() = default;
    ~ResourceCollector();

    ResourceCollector(const ResourceCollector&) = delete;
    ResourceCollector& operator=(const ResourceCollector&) = delete;
    ResourceCollector(ResourceCollector&&) = delete;
    ResourceCollector& operator=(ResourceCollector&&) = delete;

    /// Starts background sampling for rootPid at the given interval.
    void start(uint32_t rootPid,
               std::chrono::milliseconds interval = std::chrono::milliseconds(1000));

    /// Stops background sampling and waits for the worker thread to exit.
    void stop();

    /// Returns true if background sampling is currently active.
    bool isRunning() const;

    /// Returns a copy of all collected ProcessSnapshot samples.
    std::vector<ProcessSnapshot> getHistory() const;

    /// Returns a copy of all detected CorrelationEvent records.
    std::vector<CorrelationEvent> getCorrelationEvents() const;

    /// Returns the most recent ProcessNode subtree for the target PID, if available.
    std::optional<ProcessNode> latestTree() const;

private:
    void collectLoop(std::stop_token stopToken,
                     uint32_t rootPid,
                     std::chrono::milliseconds interval);

    ProcessMonitor monitor_;
    mutable std::mutex mutex_;
    std::condition_variable_any cv_;
    std::jthread worker_;
    std::atomic<bool> running_{false};

    std::vector<ProcessSnapshot> history_;
    std::vector<CorrelationEvent> correlationEvents_;
    std::optional<ProcessNode> latestTree_;
};

} // namespace seeitall::core
