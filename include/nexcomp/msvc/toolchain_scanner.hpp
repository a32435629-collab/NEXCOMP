#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace nexcomp::msvc {

struct BinaryVersion {
    std::string file;
    std::string product;
};

struct ToolBinary {
    std::string name;
    std::filesystem::path path;
    std::string host_arch;
    std::string target_arch;
    BinaryVersion version;
};

struct ToolsetInstallation {
    std::string toolset_version;
    std::filesystem::path root;
    std::vector<ToolBinary> tools;
};

struct ToolchainReport {
    std::vector<std::filesystem::path> visual_studio_roots;
    std::vector<ToolsetInstallation> toolsets;
    std::vector<std::filesystem::path> windows_sdk_versions;
    std::vector<std::string> diagnostics;
};

// Static filesystem inspection only. No compiler or discovered binary is executed.
// An explicit root may be either a VS Build Tools/Community root or VC/Tools/MSVC.
[[nodiscard]] ToolchainReport scan_local_toolchains(
    const std::filesystem::path& explicit_root = {});

} // namespace nexcomp::msvc
