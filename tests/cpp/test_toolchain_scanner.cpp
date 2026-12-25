#include "nexcomp/msvc/toolchain_scanner.hpp"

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
    assert(report.visual_studio_roots.size() == 1);
    assert(report.toolsets.size() == 1);
    assert(report.toolsets.front().toolset_version == "14.44.35207");
    assert(report.toolsets.front().tools.size() == 1);
    assert(report.toolsets.front().tools.front().name == "cl.exe");
    assert(report.toolsets.front().tools.front().host_arch == "x64");
    assert(report.toolsets.front().tools.front().target_arch == "x64");

    fs::remove_all(base, ec);
    return 0;
}
