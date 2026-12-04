#pragma once

#include "core/types.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace seeitall::core {

/// Collects live process metrics from Windows Toolhelp32 and Process APIs.
class ProcessMonitor {
public:
    ProcessMonitor() = default;
    ~ProcessMonitor() = default;

    ProcessMonitor(const ProcessMonitor&) = delete;
    ProcessMonitor& operator=(const ProcessMonitor&) = delete;
    ProcessMonitor(ProcessMonitor&&) = delete;
    ProcessMonitor& operator=(ProcessMonitor&&) = delete;

    /// Captures a snapshot of all currently running processes.
    std::vector<ProcessInfo> snapshot();

    /// Captures a snapshot of a single process by PID, or std::nullopt if not found.
    std::optional<ProcessInfo> snapshotProcess(uint32_t pid);

private:
    struct CpuSample {
        uint64_t processTime = 0;
        uint64_t systemTime = 0;
        uint64_t creationTime = 0;
    };

    std::mutex mutex_;
    std::unordered_map<uint32_t, CpuSample> prevSamples_;
};

} // namespace seeitall::core
