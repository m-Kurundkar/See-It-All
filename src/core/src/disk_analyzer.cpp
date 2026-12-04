#include "core/disk_analyzer.hpp"

#include "core/file_identifier.hpp"
#include "core/hasher.hpp"

#include <algorithm>
#include <cctype>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace seeitall::core {
namespace {

std::string normalizeExtension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    if (ext.empty()) {
        return "(none)";
    }
    for (char& ch : ext) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return ext;
}

void buildDuplicateGroups(DiskScanSummary& summary, std::stop_token stopToken) {
    std::unordered_map<uint64_t, std::vector<size_t>> bySize;
    for (size_t i = 0; i < summary.allEntries.size(); ++i) {
        const auto& entry = summary.allEntries[i];
        if (!entry.isDirectory && entry.sizeBytes > 0) {
            bySize[entry.sizeBytes].push_back(i);
        }
    }

    for (auto& [size, indices] : bySize) {
        if (stopToken.stop_requested()) {
            break;
        }
        if (indices.size() < 2) {
            continue;
        }

        std::unordered_map<std::string, std::vector<size_t>> byHash;
        for (size_t idx : indices) {
            if (stopToken.stop_requested()) {
                break;
            }
            std::string digest = Sha256::hashFile(summary.allEntries[idx].path);
            if (!digest.empty()) {
                summary.allEntries[idx].sha256 = digest;
                byHash[std::move(digest)].push_back(idx);
            }
        }

        for (auto& [digest, groupIndices] : byHash) {
            if (groupIndices.size() >= 2) {
                std::vector<DiskEntry> group;
                group.reserve(groupIndices.size());
                for (size_t idx : groupIndices) {
                    group.push_back(summary.allEntries[idx]);
                }
                summary.duplicateGroups.push_back(std::move(group));
            }
        }
    }
}

void populateLargestFiles(DiskScanSummary& summary, size_t topCount) {
    if (topCount == 0) {
        return;
    }

    std::vector<size_t> fileIndices;
    fileIndices.reserve(summary.allEntries.size());
    for (size_t i = 0; i < summary.allEntries.size(); ++i) {
        if (!summary.allEntries[i].isDirectory) {
            fileIndices.push_back(i);
        }
    }

    const size_t keepCount = (std::min)(topCount, fileIndices.size());
    std::partial_sort(
        fileIndices.begin(),
        fileIndices.begin() + static_cast<std::ptrdiff_t>(keepCount),
        fileIndices.end(),
        [&summary](size_t lhs, size_t rhs) {
            const auto& a = summary.allEntries[lhs];
            const auto& b = summary.allEntries[rhs];
            if (a.sizeBytes != b.sizeBytes) {
                return a.sizeBytes > b.sizeBytes;
            }
            return a.path < b.path;
        });

    summary.largestFiles.reserve(keepCount);
    for (size_t i = 0; i < keepCount; ++i) {
        summary.largestFiles.push_back(summary.allEntries[fileIndices[i]]);
    }
}

} // namespace

DiskScanSummary DiskAnalyzer::scanDirectory(const std::filesystem::path& root,
                                            const DiskScanOptions& options,
                                            ProgressCallback progress,
                                            std::stop_token stopToken) {
    DiskScanSummary summary;
    summary.rootPath = root.string();

    std::error_code ec;
    if (!std::filesystem::exists(root, ec) || !std::filesystem::is_directory(root, ec)) {
        return summary;
    }

    std::filesystem::recursive_directory_iterator it(
        root, std::filesystem::directory_options::skip_permission_denied, ec);
    const std::filesystem::recursive_directory_iterator end;

    for (; !ec && it != end; it.increment(ec)) {
        if (stopToken.stop_requested()) {
            break;
        }

        const auto& dirEntry = *it;
        std::error_code entryEc;

        if (dirEntry.is_directory(entryEc)) {
            ++summary.totalDirectories;
            DiskEntry entry;
            entry.path = dirEntry.path().string();
            entry.isDirectory = true;
            summary.allEntries.push_back(std::move(entry));
            continue;
        }

        if (!dirEntry.is_regular_file(entryEc)) {
            continue;
        }

        const uint64_t fileSize = dirEntry.file_size(entryEc);
        const uint64_t safeSize = entryEc ? 0 : fileSize;
        const std::string ext = normalizeExtension(dirEntry.path());

        ++summary.totalFiles;
        summary.totalSizeBytes += safeSize;
        summary.sizeByExtension[ext] += safeSize;
        summary.countByExtension[ext] += 1;

        DiskEntry entry;
        entry.path = dirEntry.path().string();
        entry.sizeBytes = safeSize;
        entry.extension = ext;
        entry.isDirectory = false;
        if (options.detectMagicBytes) {
            entry.mimeType = safeSize > 0
                                 ? FileIdentifier::identifyFile(dirEntry.path())
                                 : "application/octet-stream";
        }

        if (safeSize == 0) {
            summary.emptyFiles.push_back(entry);
        }
        if (safeSize >= options.largeFileThresholdBytes) {
            summary.largeFiles.push_back(entry);
        }

        summary.allEntries.push_back(std::move(entry));

        if (progress) {
            progress(summary.totalFiles, summary.totalSizeBytes);
        }
    }

    if (options.computeHashesForDuplicates && !stopToken.stop_requested()) {
        buildDuplicateGroups(summary, stopToken);
    }

    populateLargestFiles(summary, options.topLargestCount);
    return summary;
}

std::future<DiskScanSummary> DiskAnalyzer::scanDirectoryAsync(const std::filesystem::path& root,
                                                               const DiskScanOptions& options,
                                                               ProgressCallback progress) {
    return std::async(std::launch::async,
                      [this, root, options, cb = std::move(progress)]() mutable {
                          return scanDirectory(root, options, std::move(cb));
                      });
}

} // namespace seeitall::core
