#include "core/process_monitor.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <string_view>
#include <unordered_set>

namespace seeitall::core {
namespace {

/// RAII wrapper for Windows HANDLEs.
class UniqueHandle {
public:
    explicit UniqueHandle(HANDLE handle = nullptr) noexcept : handle_(handle) {}
    ~UniqueHandle() {
        if (valid()) {
            CloseHandle(handle_);
        }
    }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;
    UniqueHandle(UniqueHandle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = nullptr;
    }
    UniqueHandle& operator=(UniqueHandle&& other) noexcept {
        if (this != &other) {
            if (valid()) {
                CloseHandle(handle_);
            }
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }

    bool valid() const noexcept {
        return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
    }

    HANDLE get() const noexcept { return handle_; }

private:
    HANDLE handle_ = nullptr;
};

/// Converts a UTF-16 string to UTF-8 using WideCharToMultiByte.
std::string wideToUtf8(std::wstring_view wide) {
    if (wide.empty()) {
        return {};
    }
    const int srcLen = static_cast<int>(wide.size());
    const int required = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), srcLen, nullptr, 0, nullptr, nullptr);
    if (required <= 0) {
        return {};
    }
    std::string utf8(static_cast<size_t>(required), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), srcLen, utf8.data(), required, nullptr, nullptr);
    return utf8;
}

/// Converts a FILETIME to 100-nanosecond ticks since 1601-01-01.
uint64_t fileTimeToUint64(const FILETIME& ft) noexcept {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) |
           static_cast<uint64_t>(ft.dwLowDateTime);
}

/// Converts a Windows FILETIME (100ns ticks since 1601) to Unix epoch milliseconds.
int64_t fileTimeToUnixMs(uint64_t ftTicks) noexcept {
    constexpr uint64_t kEpochDiffTicks = 116444736000000000ULL;
    if (ftTicks <= kEpochDiffTicks) {
        return 0;
    }
    return static_cast<int64_t>((ftTicks - kEpochDiffTicks) / 10000ULL);
}

/// Returns total system CPU time (kernel + user) in 100ns ticks.
uint64_t querySystemCpuTime() noexcept {
    FILETIME idleFt{};
    FILETIME kernelFt{};
    FILETIME userFt{};
    if (!GetSystemTimes(&idleFt, &kernelFt, &userFt)) {
        return 0;
    }
    return fileTimeToUint64(kernelFt) + fileTimeToUint64(userFt);
}

/// Queries the full executable path for an open process handle.
std::string queryExePath(HANDLE hProcess) {
    std::wstring buf(1024, L'\0');
    DWORD size = static_cast<DWORD>(buf.size());
    if (QueryFullProcessImageNameW(hProcess, 0, buf.data(), &size)) {
        buf.resize(size);
        return wideToUtf8(buf);
    }
    if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && size > buf.size()) {
        buf.resize(size);
        if (QueryFullProcessImageNameW(hProcess, 0, buf.data(), &size)) {
            buf.resize(size);
            return wideToUtf8(buf);
        }
    }
    return {};
}

/// Populates ProcessInfo fields from a PROCESSENTRY32W and OS process handle.
struct SampleResult {
    ProcessInfo info;
    uint64_t procCpuTime = 0;
    uint64_t creationTicks = 0;
    bool hasTimes = false;
};

SampleResult collectProcessDetails(const PROCESSENTRY32W& entry, uint64_t nowTicks) {
    SampleResult result;
    ProcessInfo& info = result.info;
    info.pid = entry.th32ProcessID;
    info.parentPid = entry.th32ParentProcessID;
    info.threadCount = entry.cntThreads;
    info.name = wideToUtf8(entry.szExeFile);

    if (info.pid == 0) {
        return result;
    }

    UniqueHandle hProc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, info.pid));
    if (!hProc.valid()) {
        return result;
    }

    info.exePath = queryExePath(hProc.get());

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(
            hProc.get(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        info.workingSetBytes = static_cast<uint64_t>(pmc.WorkingSetSize);
        info.privateBytes = static_cast<uint64_t>(pmc.PrivateUsage);
    }

    IO_COUNTERS io{};
    if (GetProcessIoCounters(hProc.get(), &io)) {
        info.diskReadBytes = io.ReadTransferCount;
        info.diskWriteBytes = io.WriteTransferCount;
    }

    DWORD handleCount = 0;
    if (GetProcessHandleCount(hProc.get(), &handleCount)) {
        info.handleCount = static_cast<uint32_t>(handleCount);
    }

    FILETIME creationFt{};
    FILETIME exitFt{};
    FILETIME kernelFt{};
    FILETIME userFt{};
    if (GetProcessTimes(hProc.get(), &creationFt, &exitFt, &kernelFt, &userFt)) {
        const uint64_t creationTicks = fileTimeToUint64(creationFt);
        info.startTime = fileTimeToUnixMs(creationTicks);
        if (nowTicks > creationTicks && creationTicks > 0) {
            info.uptimeSeconds =
                static_cast<double>(nowTicks - creationTicks) / 10000000.0;
        }
        result.procCpuTime = fileTimeToUint64(kernelFt) + fileTimeToUint64(userFt);
        result.creationTicks = creationTicks;
        result.hasTimes = true;
    }

    return result;
}

} // namespace

std::vector<ProcessInfo> ProcessMonitor::snapshot() {
    std::vector<ProcessInfo> processes;

    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap.valid()) {
        return processes;
    }

    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const uint64_t nowTicks = fileTimeToUint64(nowFt);
    const uint64_t sysCpuTime = querySystemCpuTime();

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snap.get(), &entry)) {
        return processes;
    }

    std::vector<SampleResult> samples;
    do {
        samples.push_back(collectProcessDetails(entry, nowTicks));
    } while (Process32NextW(snap.get(), &entry));

    std::lock_guard<std::mutex> lock(mutex_);
    std::unordered_set<uint32_t> alivePids;
    alivePids.reserve(samples.size());
    processes.reserve(samples.size());

    for (auto& sample : samples) {
        const uint32_t pid = sample.info.pid;
        alivePids.insert(pid);

        if (sample.hasTimes && sysCpuTime > 0) {
            auto it = prevSamples_.find(pid);
            if (it != prevSamples_.end() &&
                it->second.creationTime == sample.creationTicks &&
                sysCpuTime > it->second.systemTime &&
                sample.procCpuTime >= it->second.processTime) {
                const uint64_t dProc = sample.procCpuTime - it->second.processTime;
                const uint64_t dSys = sysCpuTime - it->second.systemTime;
                const double pct =
                    100.0 * static_cast<double>(dProc) / static_cast<double>(dSys);
                sample.info.cpuPercent = std::clamp(pct, 0.0, 100.0);
            }
            prevSamples_[pid] = CpuSample{
                sample.procCpuTime,
                sysCpuTime,
                sample.creationTicks,
            };
        }

        processes.push_back(std::move(sample.info));
    }

    // Prune exited PIDs so the sample map stays bounded.
    for (auto it = prevSamples_.begin(); it != prevSamples_.end();) {
        if (alivePids.find(it->first) == alivePids.end()) {
            it = prevSamples_.erase(it);
        } else {
            ++it;
        }
    }

    return processes;
}

std::optional<ProcessInfo> ProcessMonitor::snapshotProcess(uint32_t pid) {
    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap.valid()) {
        return std::nullopt;
    }

    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const uint64_t nowTicks = fileTimeToUint64(nowFt);
    const uint64_t sysCpuTime = querySystemCpuTime();

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snap.get(), &entry)) {
        return std::nullopt;
    }

    do {
        if (entry.th32ProcessID == pid) {
            SampleResult sample = collectProcessDetails(entry, nowTicks);
            if (sample.hasTimes && sysCpuTime > 0) {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = prevSamples_.find(pid);
                if (it != prevSamples_.end() &&
                    it->second.creationTime == sample.creationTicks &&
                    sysCpuTime > it->second.systemTime &&
                    sample.procCpuTime >= it->second.processTime) {
                    const uint64_t dProc = sample.procCpuTime - it->second.processTime;
                    const uint64_t dSys = sysCpuTime - it->second.systemTime;
                    const double pct =
                        100.0 * static_cast<double>(dProc) / static_cast<double>(dSys);
                    sample.info.cpuPercent = std::clamp(pct, 0.0, 100.0);
                }
                prevSamples_[pid] = CpuSample{
                    sample.procCpuTime,
                    sysCpuTime,
                    sample.creationTicks,
                };
            }
            return sample.info;
        }
    } while (Process32NextW(snap.get(), &entry));

    return std::nullopt;
}

} // namespace seeitall::core
