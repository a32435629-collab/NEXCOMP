#include "nexcomp/research/deep_code_intelligence.hpp"

#include <cassert>

int main() {
    using namespace nexcomp::research;
    CodeAnalysisReport code;
    code.symbols = {
        {"present", "src/a.cpp", "C++", "function", "void present()", 1, true},
        {"pending", "include/api.hpp", "C++", "function", "void pending()", 4, false},
        {"pending", "include/other.hpp", "C++", "function", "int pending(int)", 8, false},
        {"ambiguous", "src/one.cpp", "C++", "function", "void ambiguous()", 10, true},
        {"ambiguous", "src/two.cpp", "C++", "function", "void ambiguous()", 10, true}
    };
    code.calls = {
        {"src/main.cpp", "main", "present", 20},
        {"src/main.cpp", "main", "missing", 21},
        {"src/main.cpp", "main", "ambiguous", 22}
    };

    const auto report = DeepCodeIntelligence{}.analyze(code);
    assert(report.warnings >= 4);
    bool unresolved = false, ambiguous = false, missing_definition = false, conflict = false;
    for (const auto& issue : report.issues) {
        unresolved |= issue.rule == "CODE001";
        ambiguous |= issue.rule == "CODE002";
        missing_definition |= issue.rule == "CODE003";
        conflict |= issue.rule == "CODE004";
    }
    assert(unresolved);
    assert(ambiguous);
    assert(missing_definition);
    assert(conflict);

    DeepCodeIntelligenceOptions limited;
    limited.max_issues = 1;
    const auto bounded = DeepCodeIntelligence{}.analyze(code, limited);
    assert(bounded.issues.size() == 1);
    assert(bounded.truncated);
    return 0;
}
