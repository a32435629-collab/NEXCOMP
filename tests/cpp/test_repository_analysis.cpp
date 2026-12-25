#include "nexcomp/research/repository_analysis.hpp"

#include <cassert>
#include <map>
#include <string>
#include <vector>

int main() {
    using namespace nexcomp;
    using namespace nexcomp::research;

    const std::string metadata = R"json({"default_branch":"main"})json";
    const std::string tree = R"json({
      "truncated": false,
      "tree": [
        {"path":"src","type":"tree"},
        {"path":"include","type":"tree"},
        {"path":"CMakeLists.txt","type":"blob","size":120},
        {"path":"README.md","type":"blob","size":80},
        {"path":"grammar/language.ebnf","type":"blob","size":64},
        {"path":"src/main.cpp","type":"blob","size":100},
        {"path":"include/app.hpp","type":"blob","size":80},
        {"path":"src/engine.cpp","type":"blob","size":120},
        {"path":"../escape.cpp","type":"blob","size":20}
      ]
    })json";

    std::vector<std::string> requested;
    RepositoryAnalyzer analyzer([&](const std::string& url) -> HttpResponse {
        requested.push_back(url);
        if (url == "https://api.github.com/repos/acme/demo")
            return {200, "application/json", metadata};
        if (url == "https://api.github.com/repos/acme/demo/git/trees/main?recursive=1")
            return {200, "application/json", tree};
        if (url.find("/src/main.cpp") != std::string::npos)
            return {200, "text/plain", "#include \"../include/app.hpp\"\nint main() { return 0; }\n"};
        if (url.find("/include/app.hpp") != std::string::npos)
            return {200, "text/plain", "#pragma once\n"};
        if (url.find("/src/engine.cpp") != std::string::npos)
            return {200, "text/plain", "#include \"../include/app.hpp\"\n"};
        return {404, "text/plain", {}};
    });

    const auto report = analyzer.analyze("acme/demo");
    assert(report.repository == "acme/demo");
    assert(report.default_branch == "main");
    assert(report.tree_entries == 8);
    assert(report.source_files == 2);
    assert(report.header_files == 1);
    assert(report.documentation_files == 1);
    assert(report.specification_files == 1);
    assert(report.manifest_files == 1);
    assert(report.entry_points.size() == 1);
    assert(report.entry_points.front() == "src/main.cpp");
    assert(report.directories.size() == 3);
    assert(report.languages.size() >= 1);
    assert(report.analyzed_source_files == 3);
    assert(report.include_references.size() == 2);
    assert(report.include_references.front().resolved == "include/app.hpp");
    assert(report.downloaded_source_bytes > 0);

    const auto invalid = analyzer.analyze("../acme/demo");
    assert(!invalid.diagnostics.empty());
    assert(invalid.analyzed_source_files == 0);

    const auto failed = RepositoryAnalyzer([](const std::string&) {
        return HttpResponse{403, "application/json", "{}"};
    }).analyze("acme/private");
    assert(failed.diagnostics.size() == 1);
    return 0;
}
