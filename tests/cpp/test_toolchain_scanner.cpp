#include "nexcomp/msvc/toolchain_scanner.hpp"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

int main() {
    namespace fs = std::filesystem;
    const auto base = fs::temp_directory_path() / "nexcomp_toolchain_scanner_test";
    std::error_code ec;
    fs::remove_all(base, ec);

    const auto tool = base / "VC" / "Tools" / "MSVC" / "14.44.35207" /
                      "bin" / "Hostx64" / "x64" / "cl.exe";
    fs::create_directories(tool.parent_path());
    std::ofstream(tool, std::ios::binary) << "fixture";

    const auto report = nexcomp::msvc::scan_local_toolchains(base);
    const auto toolset = std::find_if(report.toolsets.begin(), report.toolsets.end(),
        [](const auto& item) { return item.toolset_version == "14.44.35207"; });
    assert(toolset != report.toolsets.end());

    const auto compiler = std::find_if(toolset->tools.begin(), toolset->tools.end(),
        [](const auto& item) {
            return item.name == "cl.exe" && item.host_arch == "x64" &&
                   item.target_arch == "x64";
        });
    assert(compiler != toolset->tools.end());
    assert(compiler->path == tool);

    fs::remove_all(base, ec);
    return 0;
}
