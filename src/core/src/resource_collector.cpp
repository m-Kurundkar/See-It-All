#include "core/resource_collector.hpp"

#include "core/process_tree.hpp"

#include <cmath>
#include <sstream>

namespace seeitall::core {
namespace {

constexpr int64_t kRamSpikeThresholdBytes = 10LL * 1024 * 1024;       // 10 MiB
constexpr int64_t kDiskReadSpikeThresholdBytes = 5LL * 1024 * 1024; // 5 MiB

/// Counts total descendant processes in a ProcessNode subtree.
uint32_t countDescendants(const ProcessNode& node) {
    uint32_t count = static_cast<uint32_t>(node.children.size());
    for (const auto& child : node.children) {
        count += countDescendants(child);
    }
    return count;
}

/// Sums disk read and write bytes across a ProcessNode subtree.
void sumDiskIo(const ProcessNode& node, uint64_t& readBytes, uint64_t& writeBytes) {
    readBytes += node.info.diskReadBytes;
    writeBytes += node.info.diskWriteBytes;
    for (const auto& child : node.children) {
        sumDiskIo(child, readBytes, writeBytes);
    }
}

/// Counts total handles across a ProcessNode subtree.
uint32_t sumHandles(const ProcessNode& node) {
    uint32_t total = node.info.handleCount;
    for (const auto& child : node.children) {
        total += sumHandles(child);
    }
    return total;
}

int64_t nowEpochMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

ResourceCollector::~ResourceCollector() {
    stop();
}

void ResourceCollector::start(uint32_t rootPid, std::chrono::milliseconds interval) {
    stop();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        history_.clear();
        correlationEvents_.clear();
        latestTree_.reset();
    }

    running_.store(true);
    worker_ = std::jthread([this, rootPid, interval](std::stop_token stopToken) {
        collectLoop(stopToken, rootPid, interval);
    });
}

void ResourceCollector::stop() {
    if (worker_.joinable()) {
        worker_.request_stop();
        cv_.notify_all();
        worker_.join();
    }
    running_.store(false);
}

bool ResourceCollector::isRunning() const {
    return running_.load();
}

std::vector<ProcessSnapshot> ResourceCollector::getHistory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return history_;
}

std::vector<CorrelationEvent> ResourceCollector::getCorrelationEvents() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return correlationEvents_;
}

std::optional<ProcessNode> ResourceCollector::latestTree() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latestTree_;
}

void ResourceCollector::collectLoop(std::stop_token stopToken,
                                    uint32_t rootPid,
                                    std::chrono::milliseconds interval) {
    bool hasPrev = false;
    uint64_t prevRam = 0;
    uint64_t prevDiskRead = 0;

    while (!stopToken.stop_requested()) {
        const auto processes = monitor_.snapshot();
        const auto roots = ProcessTree::buildTree(processes);
        auto subtree = ProcessTree::findSubtree(roots, rootPid);

        if (subtree.has_value()) {
            const int64_t ts = nowEpochMs();
            uint64_t totalRead = 0;
            uint64_t totalWrite = 0;
            sumDiskIo(*subtree, totalRead, totalWrite);
            const uint32_t activeChildren = countDescendants(*subtree);

            ProcessSnapshot snap;
            snap.pid = rootPid;
            snap.timestampMs = ts;
            snap.ramBytes = subtree->totalWorkingSetBytes;
            snap.privateBytes = subtree->info.privateBytes;
            snap.cpuPercent = subtree->totalCpuPercent;
            snap.diskReadBytes = totalRead;
            snap.diskWriteBytes = totalWrite;
            snap.threadCount = subtree->totalThreads;
            snap.handleCount = sumHandles(*subtree);

            std::optional<CorrelationEvent> event;
            if (hasPrev) {
                const int64_t ramDelta =
                    static_cast<int64_t>(snap.ramBytes) - static_cast<int64_t>(prevRam);
                const int64_t diskReadDelta =
                    static_cast<int64_t>(snap.diskReadBytes) -
                    static_cast<int64_t>(prevDiskRead);

                const bool ramSpike = std::abs(ramDelta) >= kRamSpikeThresholdBytes;
                const bool diskSpike = diskReadDelta >= kDiskReadSpikeThresholdBytes;

                if (ramSpike || diskSpike) {
                    std::ostringstream desc;
                    desc << "Observed ";
                    if (ramSpike && diskSpike) {
                        desc << "RAM and disk read change";
                    } else if (ramSpike) {
                        desc << "RAM change";
                    } else {
                        desc << "disk read spike";
                    }
                    desc << " alongside " << activeChildren << " active child process(es)";

                    CorrelationEvent ev;
                    ev.timestampMs = ts;
                    ev.description = desc.str();
                    ev.ramDeltaBytes = ramDelta;
                    ev.diskReadDeltaBytes = diskReadDelta;
                    ev.activeChildCount = activeChildren;
                    event = std::move(ev);
                }
            }

            prevRam = snap.ramBytes;
            prevDiskRead = snap.diskReadBytes;
            hasPrev = true;

            std::lock_guard<std::mutex> lock(mutex_);
            history_.push_back(std::move(snap));
            if (event.has_value()) {
                correlationEvents_.push_back(std::move(*event));
            }
            latestTree_ = std::move(subtree);
        }

        std::unique_lock<std::mutex> waitLock(mutex_);
        cv_.wait_for(waitLock, stopToken, interval, [&stopToken]() {
            return stopToken.stop_requested();
        });
    }

    running_.store(false);
}

} // namespace seeitall::core
