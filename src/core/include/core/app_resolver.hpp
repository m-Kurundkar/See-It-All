#pragma once

#include "core/types.hpp"

#include <cstdint>
#include <string>

namespace seeitall::core {

/// Resolves a process or executable path to an installed application identity.
class AppResolver {
public:
    AppResolver() = default;
    ~AppResolver() = default;

    /// Resolves application metadata from Uninstall registry keys, Steam, Epic,
    /// or GOG manifests, falling back to "process" source if no match is found.
    AppIdentity resolve(uint32_t pid, const std::string& exePath = "");
};

} // namespace seeitall::core
