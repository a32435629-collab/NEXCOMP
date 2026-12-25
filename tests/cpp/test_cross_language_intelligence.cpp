#include "nexcomp/research/cross_language_intelligence.hpp"

#include <cassert>

int main() {
    using namespace nexcomp::research;

    CodeAnalysisReport code;
    code.symbols = {
        {"HttpClient", "src/http.cpp", "C++", "class", "class HttpClient", 1, true},
        {"http_client", "client.py", "Python", "class", "class http_client", 2, true},
        {"parse_json", "src/parser.cpp", "C++", "function", "void parse_json()", 10, true},
        {"parseJson", "parser.ts", "TypeScript", "function", "function parseJson()", 4, true},
        {"Node", "src/node.cpp", "C++", "struct", "struct Node", 20, true},
        {"Node", "src/other.cpp", "C++", "struct", "struct Node", 1, true},
        {"Result", "src/result.cpp", "C++", "type_alias", "using Result = int", 30, false},
        {"Result", "result.py", "Python", "class", "class Result", 1, true},
        {"unknown", "x.txt", "", "unknown", "", 1, false}
    };

    const auto report = CrossLanguageIntelligence{}.analyze(code);
    assert(report.symbols_examined == 9);
    assert(report.comparable_symbols == 8);
    assert(report.cross_language_concepts == 2);
    assert(report.concepts.size() == 2);
    assert(report.unmatched_symbols == 1);
    assert(!report.truncated);

    bool http = false;
    bool parse = false;
    for (const auto& concept : report.concepts) {
        assert(concept.languages.size() == 2);
        if (concept.key == "class:httpclient") {
            http = true;
            assert(concept.variants.size() == 2);
        }
        if (concept.key == "callable:parsejson") {
            parse = true;
            assert(concept.variants.size() == 2);
        }
    }
    assert(http && parse);

    CrossLanguageIntelligenceOptions include_single;
    include_single.include_single_language_symbols = true;
    const auto expanded = CrossLanguageIntelligence{}.analyze(code, include_single);
    assert(expanded.concepts.size() == 5);

    CrossLanguageIntelligenceOptions limited;
    limited.max_concepts = 1;
    const auto bounded = CrossLanguageIntelligence{}.analyze(code, limited);
    assert(bounded.concepts.size() == 1);
    assert(bounded.truncated);
    return 0;
}
