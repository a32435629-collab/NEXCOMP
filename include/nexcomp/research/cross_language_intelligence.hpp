#pragma once

#include "nexcomp/research/code_analysis.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

struct LanguageSymbolVariant {
    std::string language;
    std::string name;
    std::string file;
    std::string signature;
    std::size_t line{};
};

struct CrossLanguageConcept {
    std::string key;
    std::string canonical_kind;
    std::vector<LanguageSymbolVariant> variants;
    std::vector<std::string> languages;
};

struct CrossLanguageIntelligenceOptions {
    std::size_t max_concepts{4000};
    std::size_t min_distinct_languages{2};
    bool include_single_language_symbols{false};
};

struct CrossLanguageIntelligenceReport {
    std::vector<CrossLanguageConcept> concepts;
    std::size_t symbols_examined{};
    std::size_t comparable_symbols{};
    std::size_t cross_language_concepts{};
    std::size_t unmatched_symbols{};
    bool truncated{false};
    std::vector<std::string> diagnostics;
};

class CrossLanguageIntelligence {
public:
    [[nodiscard]] CrossLanguageIntelligenceReport analyze(
        const CodeAnalysisReport& code,
        const CrossLanguageIntelligenceOptions& options = {}) const;
};

} // namespace nexcomp::research
