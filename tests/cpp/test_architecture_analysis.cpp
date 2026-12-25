#include "nexcomp/research/architecture_analysis.hpp"

#include <cassert>
#include <string>
#include <vector>

int main() {
    using namespace nexcomp::research;

    std::vector<ArchitectureFile> files = {
        {"src/main.cpp", "source", true},
        {"src/engine.cpp", "source", false},
        {"include/engine.hpp", "header", false},
        {"tests/engine_test.cpp", "source", false},
        {"docs/design.md", "documentation", false}
    };
    std::vector<ArchitectureInclude> includes = {
        {"src/main.cpp", "include/engine.hpp"},
        {"src/engine.cpp", "include/engine.hpp"},
        {"include/engine.hpp", "src/engine.cpp"},
        {"tests/engine_test.cpp", "include/engine.hpp"},
        {"src/main.cpp", ""}
    };
    CodeAnalysisReport code;
    code.symbols.push_back({"Engine", "src/engine.cpp", "C++", "class", "class Engine", 1, true});
    code.symbols.push_back({"run", "src/engine.cpp", "C++", "function", "void run()", 4, true});
    code.calls.push_back({"src/main.cpp", {}, "run", 12});
    code.type_references.push_back({"src/main.cpp", "Engine", 8});

    const auto report = ArchitectureAnalyzer{}.analyze(files, includes, code);
    assert(report.nodes.size() == 5);
    assert(report.edges.size() == 6);
    assert(report.cycles.size() == 1);
    assert(report.cycles.front().files.size() == 2);
    assert(report.unresolved_include_edges == 1);
    assert(report.layers.size() >= 3);
    assert(!report.hotspots.empty());
    assert(report.nodes.front().entry_point);
    assert(report.nodes.front().outgoing >= 2);
    return 0;
}
