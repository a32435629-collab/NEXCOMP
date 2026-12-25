#include "nexcomp/research/msvc_research.hpp"

#include "nexcomp/net/http_client.hpp"
#include "nexcomp/research/html_extractor.hpp"

#include <array>
#include <exception>
#include <string_view>
#include <utility>

namespace nexcomp::research {
namespace {

struct Seed {
    std::string_view title;
    std::string_view url;
};

// Keep this list focused on primary Microsoft documentation and release notes.
// The version overview and release notes track the current stable and preview
// compiler branches; the remaining pages cover the toolchain's major components.
constexpr std::array<Seed, 17> seeds{{
    {"MSVC compiler versions and toolsets",
     "https://learn.microsoft.com/en-us/cpp/overview/compiler-versions?view=msvc-170"},
    {"What's new for MSVC Build Tools",
     "https://learn.microsoft.com/en-us/cpp/overview/what-s-new-for-msvc?view=msvc-170"},
    {"MSVC binary compatibility from 2015 onward",
     "https://learn.microsoft.com/en-us/cpp/porting/binary-compat-2015-2017?view=msvc-170"},
    {"MSVC compiler options reference",
     "https://learn.microsoft.com/en-us/cpp/build/reference/compiler-options?view=msvc-170"},
    {"Compiler command-line syntax",
     "https://learn.microsoft.com/en-us/cpp/build/reference/compiler-command-line-syntax?view=msvc-170"},
    {"Linker input files and compatibility",
     "https://learn.microsoft.com/en-us/cpp/build/reference/linker-input-files?view=msvc-170"},
    {"Whole program optimization /GL",
     "https://learn.microsoft.com/en-us/cpp/build/reference/gl-whole-program-optimization?view=msvc-170"},
    {"Link-time code generation /LTCG",
     "https://learn.microsoft.com/en-us/cpp/build/reference/ltcg-link-time-code-generation?view=msvc-170"},
    {"Compiler version reporting /Bv",
     "https://learn.microsoft.com/en-us/cpp/build/reference/bv-print-the-full-version?view=msvc-170"},
    {"DUMPBIN reference",
     "https://learn.microsoft.com/en-us/cpp/build/reference/dumpbin-reference?view=msvc-170"},
    {"LIB reference",
     "https://learn.microsoft.com/en-us/cpp/build/reference/microsoft-library-manager-reference?view=msvc-170"},
    {"MASM reference",
     "https://learn.microsoft.com/en-us/cpp/assembler/masm/microsoft-macro-assembler-reference?view=msvc-170"},
    {"Resource compiler reference",
     "https://learn.microsoft.com/en-us/windows/win32/menurc/resource-compiler"},
    {"PE format specification",
     "https://learn.microsoft.com/en-us/windows/win32/debug/pe-format"},
    {"C runtime library reference",
     "https://learn.microsoft.com/en-us/cpp/c-runtime-library/c-run-time-library-reference?view=msvc-170"},
    {"C++ standard library overview",
     "https://learn.microsoft.com/en-us/cpp/standard-library/cpp-standard-library-overview?view=msvc-170"},
    {"MSVC Build Tools preview updates December 2026",
     "https://devblogs.microsoft.com/cppblog/msvc-build-tools-preview-updates-december-2026/"}
}};

} // namespace

ResearchReport study_msvc(KnowledgeBase& knowledge) {
    ResearchReport report;
    const HttpClient http;

    for (const auto& seed : seeds) {
        ResearchItem item;
        item.url = std::string(seed.url);
        item.title = std::string(seed.title);

        try {
            const auto response = http.get(item.url);
            if (response.status < 200 || response.status >= 300) {
                item.status = "FAILED";
                item.detail = "HTTP status " + std::to_string(response.status);
                ++report.failed;
                report.items.push_back(std::move(item));
                continue;
            }

            const auto page = extract_html(response.body);
            const auto title = page.title.empty() ? item.title : page.title;
            if (page.text.size() < 200) {
                item.status = "SKIPPED";
                item.detail = "Not enough readable page text";
                ++report.skipped;
            } else if (knowledge.save(item.url, title, page.text)) {
                item.status = "INDEXED";
                item.title = title;
                item.detail = std::to_string(page.text.size()) + " characters";
                ++report.indexed;
            } else {
                item.status = "UNCHANGED";
                item.title = title;
                item.detail = "Already indexed or unchanged";
                ++report.skipped;
            }
        } catch (const std::exception& error) {
            item.status = "FAILED";
            item.detail = error.what();
            ++report.failed;
        }

        report.items.push_back(std::move(item));
    }

    return report;
}

} // namespace nexcomp::research
