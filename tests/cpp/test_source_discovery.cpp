#include "nexcomp/research/source_discovery.hpp"

#include <cassert>
#include <stdexcept>
#include <string>

using namespace nexcomp::research;

int main() {
    std::string requested;
    const std::string github = R"json({
      "total_count": 2,
      "items": [
        {"full_name":"llvm/llvm-project","html_url":"https://github.com/llvm/llvm-project","description":"LLVM compiler infrastructure and Clang","stargazers_count":50000},
        {"full_name":"bad/example","html_url":"javascript:alert(1)","description":"compiler project","stargazers_count":1}
      ]
    })json";
    SourceDiscoveryEngine engine([&](const std::string& url) {
        requested = url;
        return nexcomp::HttpResponse{200, "application/json", github};
    });

    auto report = engine.discover("compiler");
    assert(report.catalog_searched);
    assert(report.github_searched && report.github_succeeded);
    assert(requested.find("api.github.com/search/repositories") != std::string::npos);
    assert(!report.candidates.empty());
    assert(report.candidates.size() <= 12);
    for (const auto& candidate : report.candidates) {
        assert(candidate.url.rfind("https://", 0) == 0);
        assert(candidate.relevance >= 0.05);
        assert(candidate.trust > 0.0);
    }
    assert(report.candidates.front().title == "llvm/llvm-project" ||
           report.candidates.front().title == "LLVM documentation" ||
           report.candidates.front().title == "GCC documentation" ||
           report.candidates.front().title == "Clang documentation");

    SourceDiscoveryOptions offline;
    offline.include_github = false;
    auto curated = engine.discover("msvc", offline);
    assert(curated.catalog_searched);
    assert(!curated.github_searched);
    assert(curated.candidates.size() >= 2);
    assert(curated.candidates.front().domain == "learn.microsoft.com");

    bool rejected = false;
    try { (void)engine.discover("   "); }
    catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    return 0;
}
