#include "nexcomp/research/semantic_architecture.hpp"

#include <cassert>
#include <string>

int main() {
    using namespace nexcomp::research;

    ArchitectureAnalysisReport architecture;
    architecture.nodes = {
        {"include/api.hpp", "public-api", 0, 1, 0.0, false},
        {"src/internal.cpp", "implementation", 1, 0, 0.0, false},
        {"tests/api_test.cpp", "tests", 0, 0, 0.0, false}
    };
    architecture.edges = {
        {"include/api.hpp", "src/internal.cpp", "include", 12},
        {"src/internal.cpp", "tests/api_test.cpp", "call", 30}
    };

    CodeAnalysisReport code;
    code.symbols = {
        {"Widget", "include/api.hpp", "C++", "class", "class Widget", 4, false},
        {"Widget", "src/internal.cpp", "C++", "class", "class Widget", 4, true},
        {"build", "src/a.cpp", "C++", "function", "Widget build(int)", 10, true},
        {"build", "src/b.cpp", "C++", "function", "Widget build(int)", 10, true},
        {"run", "include/api.hpp", "C++", "function", "void run(int)", 20, false},
        {"run", "src/internal.cpp", "C++", "function", "void run()", 22, true}
    };

    const auto report = SemanticArchitectureAnalyzer{}.analyze(architecture, code);
    assert(report.errors == 2);
    assert(report.warnings >= 2);
    bool found_layer = false, found_duplicate = false, found_signature = false;
    for (const auto& finding : report.findings) {
        found_layer |= finding.rule == "ARCH001";
        found_duplicate |= finding.rule == "API002";
        found_signature |= finding.rule == "API003";
    }
    assert(found_layer);
    assert(found_duplicate);
    assert(found_signature);

    SemanticArchitectureOptions limited;
    limited.max_findings = 1;
    const auto bounded = SemanticArchitectureAnalyzer{}.analyze(architecture, code, limited);
    assert(bounded.findings.size() == 1);
    assert(bounded.truncated);
    return 0;
}
