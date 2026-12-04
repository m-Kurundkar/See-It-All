#include "core/app_resolver.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace seeitall::core {
namespace {

namespace fs = std::filesystem;

/// Converts a UTF-16 string to UTF-8.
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

/// Converts a UTF-8 string to UTF-16.
std::wstring utf8ToWide(std::string_view utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int srcLen = static_cast<int>(utf8.size());
    const int required =
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), srcLen, nullptr, 0);
    if (required <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(required), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), srcLen, wide.data(), required);
    return wide;
}

/// Case-insensitive ASCII comparison.
bool iequalsAscii(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

/// Normalizes a Windows path for case-insensitive directory prefix matching.
std::string normalizePath(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (char ch : raw) {
        if (ch == '/') {
            ch = '\\';
        } else {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        if (ch == '\\' && !out.empty() && out.back() == '\\') {
            continue;
        }
        out.push_back(ch);
    }
    while (out.size() > 3 && out.back() == '\\') {
        out.pop_back();
    }
    return out;
}

/// Returns true if fileNorm is equal to or inside dirNorm.
bool isPathUnder(std::string_view fileNorm, std::string_view dirNorm) {
    if (dirNorm.empty() || fileNorm.size() < dirNorm.size()) {
        return false;
    }
    if (fileNorm.compare(0, dirNorm.size(), dirNorm) != 0) {
        return false;
    }
    return fileNorm.size() == dirNorm.size() || fileNorm[dirNorm.size()] == '\\';
}

/// Queries the full executable path for a PID via QueryFullProcessImageNameW.
std::string queryProcessExePath(uint32_t pid) {
    if (pid == 0) {
        return {};
    }
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc == nullptr) {
        return {};
    }
    std::wstring buf(1024, L'\0');
    DWORD size = static_cast<DWORD>(buf.size());
    std::string result;
    if (QueryFullProcessImageNameW(hProc, 0, buf.data(), &size)) {
        buf.resize(size);
        result = wideToUtf8(buf);
    }
    CloseHandle(hProc);
    return result;
}

/// Reads a REG_SZ or REG_EXPAND_SZ value from an open HKEY.
std::string readRegString(HKEY hKey, const wchar_t* valueName) {
    DWORD type = 0;
    DWORD byteSize = 0;
    if (RegQueryValueExW(hKey, valueName, nullptr, &type, nullptr, &byteSize) !=
            ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || byteSize == 0) {
        return {};
    }
    std::wstring buf(byteSize / sizeof(wchar_t), L'\0');
    if (RegQueryValueExW(hKey,
                         valueName,
                         nullptr,
                         &type,
                         reinterpret_cast<LPBYTE>(buf.data()),
                         &byteSize) != ERROR_SUCCESS) {
        return {};
    }
    while (!buf.empty() && buf.back() == L'\0') {
        buf.pop_back();
    }
    return wideToUtf8(buf);
}

/// Reads an entire text file into a std::string.
std::string readTextFile(const fs::path& filePath) {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) {
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

/// Unescapes \\ and \" in VDF/JSON string literals.
std::string unescapeQuoted(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\\' && i + 1 < raw.size()) {
            const char next = raw[i + 1];
            if (next == '\\' || next == '"' || next == '/') {
                out.push_back(next);
                ++i;
                continue;
            }
        }
        out.push_back(raw[i]);
    }
    return out;
}

/// Extracts all values for a given key from Valve VDF/ACF text.
std::vector<std::string> extractVdfValues(const std::string& content,
                                          std::string_view targetKey) {
    std::vector<std::string> values;
    size_t pos = 0;
    auto readQuoted = [&](std::string& out) -> bool {
        while (pos < content.size() && content[pos] != '"') {
            if (content[pos] == '{' || content[pos] == '}') {
                return false;
            }
            ++pos;
        }
        if (pos >= content.size()) {
            return false;
        }
        ++pos; // skip opening quote
        const size_t start = pos;
        while (pos < content.size()) {
            if (content[pos] == '\\' && pos + 1 < content.size()) {
                pos += 2;
                continue;
            }
            if (content[pos] == '"') {
                out = unescapeQuoted(
                    std::string_view(content).substr(start, pos - start));
                ++pos;
                return true;
            }
            ++pos;
        }
        return false;
    };

    while (pos < content.size()) {
        if (content[pos] != '"') {
            ++pos;
            continue;
        }
        std::string key;
        if (!readQuoted(key)) {
            continue;
        }
        // Skip whitespace before checking for value quote.
        while (pos < content.size() &&
               std::isspace(static_cast<unsigned char>(content[pos]))) {
            ++pos;
        }
        if (pos < content.size() && content[pos] == '"') {
            std::string val;
            if (readQuoted(val) && iequalsAscii(key, targetKey)) {
                values.push_back(std::move(val));
            }
        }
    }
    return values;
}

/// Extracts a single string field from a JSON document by key name.
std::string extractJsonStringField(const std::string& content,
                                   std::string_view targetKey) {
    const std::string needle = "\"" + std::string(targetKey) + "\"";
    size_t pos = 0;
    while ((pos = content.find(needle, pos)) != std::string::npos) {
        pos += needle.size();
        while (pos < content.size() &&
               std::isspace(static_cast<unsigned char>(content[pos]))) {
            ++pos;
        }
        if (pos >= content.size() || content[pos] != ':') {
            continue;
        }
        ++pos;
        while (pos < content.size() &&
               std::isspace(static_cast<unsigned char>(content[pos]))) {
            ++pos;
        }
        if (pos >= content.size() || content[pos] != '"') {
            continue;
        }
        ++pos;
        const size_t start = pos;
        while (pos < content.size()) {
            if (content[pos] == '\\' && pos + 1 < content.size()) {
                pos += 2;
                continue;
            }
            if (content[pos] == '"') {
                return unescapeQuoted(
                    std::string_view(content).substr(start, pos - start));
            }
            ++pos;
        }
    }
    return {};
}

/// Strips quotes and trailing icon index (e.g., ",0") from DisplayIcon strings.
std::string cleanDisplayIconPath(std::string_view raw) {
    while (!raw.empty() &&
           std::isspace(static_cast<unsigned char>(raw.front()))) {
        raw.remove_prefix(1);
    }
    if (!raw.empty() && raw.front() == '"') {
        raw.remove_prefix(1);
        const size_t closeQuote = raw.find('"');
        if (closeQuote != std::string_view::npos) {
            raw = raw.substr(0, closeQuote);
        }
    } else {
        const size_t comma = raw.rfind(',');
        if (comma != std::string_view::npos) {
            raw = raw.substr(0, comma);
        }
    }
    while (!raw.empty() &&
           std::isspace(static_cast<unsigned char>(raw.back()))) {
        raw.remove_suffix(1);
    }
    return std::string(raw);
}

/// Checks Steam library folders and appmanifest_*.acf files.
std::optional<AppIdentity> resolveFromSteam(const std::string& exeNorm,
                                            const std::string& resolvedExe) {
    HKEY hSteam = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Valve\\Steam",
                      0,
                      KEY_READ,
                      &hSteam) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    const std::string steamPath = readRegString(hSteam, L"SteamPath");
    RegCloseKey(hSteam);

    if (steamPath.empty()) {
        return std::nullopt;
    }

    std::vector<fs::path> libraryRoots;
    libraryRoots.emplace_back(utf8ToWide(steamPath));

    const fs::path vdfPath =
        fs::path(utf8ToWide(steamPath)) / L"steamapps" / L"libraryfolders.vdf";
    std::error_code ec;
    if (fs::exists(vdfPath, ec)) {
        const std::string vdfContent = readTextFile(vdfPath);
        for (const auto& libPath : extractVdfValues(vdfContent, "path")) {
            libraryRoots.emplace_back(utf8ToWide(libPath));
        }
    }

    for (const auto& libRoot : libraryRoots) {
        const fs::path steamapps = libRoot / L"steamapps";
        if (!fs::exists(steamapps, ec) || !fs::is_directory(steamapps, ec)) {
            continue;
        }
        for (const auto& entry : fs::directory_iterator(steamapps, ec)) {
            if (!entry.is_regular_file(ec)) {
                continue;
            }
            const std::wstring fname = entry.path().filename().wstring();
            if (fname.rfind(L"appmanifest_", 0) != 0 ||
                entry.path().extension() != L".acf") {
                continue;
            }
            const std::string acf = readTextFile(entry.path());
            const auto names = extractVdfValues(acf, "name");
            const auto dirs = extractVdfValues(acf, "installdir");
            if (names.empty() || dirs.empty()) {
                continue;
            }
            const fs::path installPath =
                steamapps / L"common" / utf8ToWide(dirs.front());
            const std::string installUtf8 = wideToUtf8(installPath.wstring());
            if (isPathUnder(exeNorm, normalizePath(installUtf8))) {
                AppIdentity id;
                id.displayName = names.front();
                id.installDirectory = installUtf8;
                id.exePath = resolvedExe;
                id.source = "steam";
                return id;
            }
        }
    }

    return std::nullopt;
}

/// Checks Epic Games Launcher manifests under %ProgramData%.
std::optional<AppIdentity> resolveFromEpic(const std::string& exeNorm,
                                           const std::string& resolvedExe) {
    std::wstring programData(512, L'\0');
    DWORD len = GetEnvironmentVariableW(
        L"ProgramData", programData.data(), static_cast<DWORD>(programData.size()));
    if (len == 0 || len >= programData.size()) {
        programData = L"C:\\ProgramData";
    } else {
        programData.resize(len);
    }

    const fs::path manifestsDir = fs::path(programData) / L"Epic" /
                                  L"EpicGamesLauncher" / L"Data" / L"Manifests";
    std::error_code ec;
    if (!fs::exists(manifestsDir, ec) || !fs::is_directory(manifestsDir, ec)) {
        return std::nullopt;
    }

    for (const auto& entry : fs::directory_iterator(manifestsDir, ec)) {
        if (!entry.is_regular_file(ec) || entry.path().extension() != L".item") {
            continue;
        }
        const std::string json = readTextFile(entry.path());
        const std::string installLoc =
            extractJsonStringField(json, "InstallLocation");
        if (installLoc.empty()) {
            continue;
        }
        if (isPathUnder(exeNorm, normalizePath(installLoc))) {
            AppIdentity id;
            id.displayName = extractJsonStringField(json, "DisplayName");
            id.installDirectory = installLoc;
            id.exePath = resolvedExe;
            id.source = "epic";
            id.version = extractJsonStringField(json, "AppVersionString");
            return id;
        }
    }

    return std::nullopt;
}

/// Checks GOG.com registry entries.
std::optional<AppIdentity> resolveFromGog(const std::string& exeNorm,
                                          const std::string& resolvedExe) {
    HKEY hGog = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SOFTWARE\\WOW6432Node\\GOG.com\\Games",
                      0,
                      KEY_READ,
                      &hGog) != ERROR_SUCCESS) {
        return std::nullopt;
    }

    DWORD subkeyCount = 0;
    RegQueryInfoKeyW(hGog, nullptr, nullptr, nullptr, &subkeyCount, nullptr,
                     nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);

    std::optional<AppIdentity> result;
    for (DWORD i = 0; i < subkeyCount; ++i) {
        wchar_t subName[256]{};
        DWORD subNameLen = static_cast<DWORD>(std::size(subName));
        if (RegEnumKeyExW(hGog, i, subName, &subNameLen, nullptr, nullptr,
                          nullptr, nullptr) != ERROR_SUCCESS) {
            continue;
        }
        HKEY hGame = nullptr;
        if (RegOpenKeyExW(hGog, subName, 0, KEY_READ, &hGame) != ERROR_SUCCESS) {
            continue;
        }
        const std::string gamePath = readRegString(hGame, L"path");
        if (!gamePath.empty() && isPathUnder(exeNorm, normalizePath(gamePath))) {
            AppIdentity id;
            id.displayName = readRegString(hGame, L"gameName");
            id.installDirectory = gamePath;
            id.exePath = resolvedExe;
            id.source = "gog";
            id.version = readRegString(hGame, L"ver");
            result = std::move(id);
            RegCloseKey(hGame);
            break;
        }
        RegCloseKey(hGame);
    }

    RegCloseKey(hGog);
    return result;
}

/// Checks Windows Uninstall registry keys under HKLM, WOW6432Node, and HKCU.
std::optional<AppIdentity> resolveFromUninstallRegistry(
    const std::string& exeNorm,
    const std::string& resolvedExe) {
    struct RegLocation {
        HKEY root;
        const wchar_t* path;
    };
    const RegLocation locations[] = {
        {HKEY_LOCAL_MACHINE,
         L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"},
        {HKEY_LOCAL_MACHINE,
         L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"},
        {HKEY_CURRENT_USER,
         L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"},
    };

    for (const auto& loc : locations) {
        HKEY hUninstall = nullptr;
        if (RegOpenKeyExW(loc.root, loc.path, 0, KEY_READ, &hUninstall) !=
            ERROR_SUCCESS) {
            continue;
        }

        DWORD subkeyCount = 0;
        RegQueryInfoKeyW(hUninstall, nullptr, nullptr, nullptr, &subkeyCount,
                         nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                         nullptr);

        for (DWORD i = 0; i < subkeyCount; ++i) {
            wchar_t subName[256]{};
            DWORD subNameLen = static_cast<DWORD>(std::size(subName));
            if (RegEnumKeyExW(hUninstall, i, subName, &subNameLen, nullptr,
                              nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
                continue;
            }
            HKEY hApp = nullptr;
            if (RegOpenKeyExW(hUninstall, subName, 0, KEY_READ, &hApp) !=
                ERROR_SUCCESS) {
                continue;
            }

            const std::string displayName = readRegString(hApp, L"DisplayName");
            if (displayName.empty()) {
                RegCloseKey(hApp);
                continue;
            }

            const std::string installLoc = readRegString(hApp, L"InstallLocation");
            const std::string iconPath =
                cleanDisplayIconPath(readRegString(hApp, L"DisplayIcon"));

            bool matched = false;
            if (!installLoc.empty() &&
                isPathUnder(exeNorm, normalizePath(installLoc))) {
                matched = true;
            } else if (!iconPath.empty() &&
                       normalizePath(iconPath) == exeNorm) {
                matched = true;
            }

            if (matched) {
                AppIdentity id;
                id.displayName = displayName;
                id.installDirectory = installLoc;
                if (id.installDirectory.empty() && !resolvedExe.empty()) {
                    id.installDirectory = wideToUtf8(
                        fs::path(utf8ToWide(resolvedExe)).parent_path().wstring());
                }
                id.exePath = resolvedExe;
                id.source = "registry";
                id.version = readRegString(hApp, L"DisplayVersion");
                id.publisher = readRegString(hApp, L"Publisher");
                RegCloseKey(hApp);
                RegCloseKey(hUninstall);
                return id;
            }

            RegCloseKey(hApp);
        }

        RegCloseKey(hUninstall);
    }

    return std::nullopt;
}

} // namespace

AppIdentity AppResolver::resolve(uint32_t pid, const std::string& exePath) {
    std::string resolvedExe = exePath;
    if (resolvedExe.empty() && pid != 0) {
        resolvedExe = queryProcessExePath(pid);
    }

    if (!resolvedExe.empty()) {
        const std::string exeNorm = normalizePath(resolvedExe);

        if (auto steam = resolveFromSteam(exeNorm, resolvedExe)) {
            return *steam;
        }
        if (auto epic = resolveFromEpic(exeNorm, resolvedExe)) {
            return *epic;
        }
        if (auto gog = resolveFromGog(exeNorm, resolvedExe)) {
            return *gog;
        }
        if (auto reg = resolveFromUninstallRegistry(exeNorm, resolvedExe)) {
            return *reg;
        }
    }

    AppIdentity fallback;
    fallback.exePath = resolvedExe;
    fallback.source = "process";
    if (!resolvedExe.empty()) {
        const fs::path p(utf8ToWide(resolvedExe));
        fallback.displayName = wideToUtf8(p.stem().wstring());
        if (fallback.displayName.empty()) {
            fallback.displayName = wideToUtf8(p.filename().wstring());
        }
        fallback.installDirectory = wideToUtf8(p.parent_path().wstring());
    } else {
        fallback.displayName = "PID " + std::to_string(pid);
    }
    return fallback;
}

} // namespace seeitall::core
