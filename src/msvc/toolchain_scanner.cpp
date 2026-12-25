#include "nexcomp/msvc/toolchain_scanner.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <set>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winver.h>
#endif

namespace nexcomp::msvc {
namespace {

std::string env_value(const char* name) {
#ifdef _WIN32
    char* value = nullptr;
    size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || value == nullptr) return {};
    std::string result(value);
    std::free(value);
    return result;
#else
    if (const char* value = std::getenv(name)) return value;
    return {};
#endif
}

bool path_is_directory(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::path_is_directory(path, ec);
}

std::string version_of(const std::filesystem::path& path) {
    return path.filename().string();
}

BinaryVersion read_version(const std::filesystem::path& path) {
    BinaryVersion result;
#ifdef _WIN32
    DWORD ignored = 0;
    const auto native = path.wstring();
    const DWORD size = GetFileVersionInfoSizeW(native.c_str(), &ignored);
    if (size == 0) return result;

    std::vector<unsigned char> data(size);
    if (!GetFileVersionInfoW(native.c_str(), 0, size, data.data())) return result;

    VS_FIXEDFILEINFO* info = nullptr;
    UINT length = 0;
    if (VerQueryValueW(data.data(), L"\\", reinterpret_cast<void**>(&info), &length) &&
        info && length >= sizeof(VS_FIXEDFILEINFO)) {
        auto format = [](DWORD ms, DWORD ls) {
            return std::to_string(HIWORD(ms)) + "." + std::to_string(LOWORD(ms)) + "." +
                   std::to_string(HIWORD(ls)) + "." + std::to_string(LOWORD(ls));
        };
        result.file = format(info->dwFileVersionMS, info->dwFileVersionLS);
        result.product = format(info->dwProductVersionMS, info->dwProductVersionLS);
    }
#else
    (void)path;
#endif
    return result;
}

void add_unique(std::vector<std::filesystem::path>& paths,
                const std::filesystem::path& candidate) {
    if (candidate.empty() || !path_is_directory(candidate)) return;
    const auto normalized = candidate.lexically_normal();
    if (std::find(paths.begin(), paths.end(), normalized) == paths.end())
        paths.push_back(normalized);
}

std::filesystem::path toolsets_directory(const std::filesystem::path& root) {
    if (root.filename() == "MSVC" && path_is_directory(root)) return root;
    const auto candidate = root / "VC" / "Tools" / "MSVC";
    if (path_is_directory(candidate)) return candidate;
    if (path_is_directory(root / "Tools" / "MSVC")) return root / "Tools" / "MSVC";
    return {};
}

void scan_toolset(const std::filesystem::path& toolset_root,
                  ToolsetInstallation& installation) {
    static constexpr std::array<std::string_view, 6> tool_names{
        "cl.exe", "link.exe", "lib.exe", "dumpbin.exe", "ml.exe", "ml64.exe"
    };
    static constexpr std::array<std::string_view, 4> architectures{
        "x86", "x64", "arm", "arm64"
    };

    installation.toolset_version = version_of(toolset_root);
    installation.root = toolset_root;

    std::error_code ec;
    for (const auto& host_entry : std::filesystem::directory_iterator(toolset_root / "bin", ec)) {
        if (ec || !host_entry.path_is_directory()) continue;
        const auto host_name = host_entry.path().filename().string();
        if (host_name.rfind("Host", 0) != 0) continue;
        const auto host_arch = host_name.substr(4);

        for (const auto target_arch_view : architectures) {
            const std::string target_arch(target_arch_view);
            const auto target_dir = host_entry.path() / target_arch;
            if (!path_is_directory(target_dir)) continue;

            for (const auto tool_name_view : tool_names) {
                const std::string tool_name(tool_name_view);
                const auto path = target_dir / tool_name;
                if (!std::filesystem::is_regular_file(path, ec)) continue;
                installation.tools.push_back(
                    ToolBinary{tool_name, path, host_arch, target_arch, read_version(path)});
            }
        }
    }
}

} // namespace

ToolchainReport scan_local_toolchains(const std::filesystem::path& explicit_root) {
    ToolchainReport report;
    std::vector<std::filesystem::path> roots;

    add_unique(roots, explicit_root);
    add_unique(roots, env_value("NEXCOMP_VS_ROOT"));
    add_unique(roots, env_value("VSINSTALLDIR"));

#ifdef _WIN32
    add_unique(roots, "C:/Program Files/Microsoft Visual Studio/2022/BuildTools");
    add_unique(roots, "C:/Program Files/Microsoft Visual Studio/2022/Community");
    add_unique(roots, "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools");
    add_unique(roots, "C:/Program Files (x86)/Microsoft Visual Studio/2022/Community");
    add_unique(roots, "D:/DevTools/VS2022/BuildTools");

    const auto program_files_x86 = env_value("ProgramFiles(x86)");
    if (!program_files_x86.empty())
        add_unique(report.windows_sdk_versions,
                   std::filesystem::path(program_files_x86) / "Windows Kits" / "10" / "Lib");
    const auto program_files = env_value("ProgramFiles");
    if (!program_files.empty())
        add_unique(report.windows_sdk_versions,
                   std::filesystem::path(program_files) / "Windows Kits" / "10" / "Lib");
#endif

    std::set<std::filesystem::path> scanned_toolsets;
    for (const auto& root : roots) {
        const auto directory = toolsets_directory(root);
        if (directory.empty()) {
            report.diagnostics.push_back("No VC/Tools/MSVC directory under: " + root.string());
            continue;
        }
        report.visual_studio_roots.push_back(root);
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
            if (ec || !entry.path_is_directory()) continue;
            if (!scanned_toolsets.insert(entry.path().lexically_normal()).second) continue;
            ToolsetInstallation installation;
            scan_toolset(entry.path(), installation);
            report.toolsets.push_back(std::move(installation));
        }
    }

    if (report.visual_studio_roots.empty())
        report.diagnostics.push_back(
            "No Visual Studio installation found. Set NEXCOMP_VS_ROOT or pass an explicit root.");

    // Record Windows SDK version directories without executing SDK tools.
    std::vector<std::filesystem::path> sdk_versions;
    for (const auto& lib_root : report.windows_sdk_versions) {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(lib_root, ec)) {
            if (ec || !entry.path_is_directory()) continue;
            sdk_versions.push_back(entry.path());
        }
    }
    report.windows_sdk_versions = std::move(sdk_versions);
    std::sort(report.toolsets.begin(), report.toolsets.end(),
              [](const auto& a, const auto& b) {
                  return a.toolset_version < b.toolset_version;
              });
    return report;
}

} // namespace nexcomp::msvc
