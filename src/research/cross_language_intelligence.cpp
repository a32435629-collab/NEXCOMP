#include "nexcomp/research/cross_language_intelligence.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace nexcomp::research {
namespace {

std::string normalize_identifier(const std::string& value) {
    std::string result;
    result.reserve(value.size());
    for (unsigned char c : value) {
        if (std::isalnum(c))
            result.push_back(static_cast<char>(std::tolower(c)));
    }
    return result;
}

std::string canonical_kind(const std::string& kind) {
    if (kind == "function" || kind == "method") return "callable";
    if (kind == "class") return "class";
    if (kind == "struct" || kind == "record") return "record";
    if (kind == "interface" || kind == "trait" || kind == "protocol") return "contract";
    if (kind == "enum") return "enumeration";
    if (kind == "namespace" || kind == "module" || kind == "package") return "module";
    if (kind == "type_alias" || kind == "type" || kind == "alias") return "type";
    return {};
}

} // namespace

CrossLanguageIntelligenceReport CrossLanguageIntelligence::analyze(
    const CodeAnalysisReport& code,
    const CrossLanguageIntelligenceOptions& options) const {
    CrossLanguageIntelligenceReport report;
    report.symbols_examined = code.symbols.size();

    const auto max_concepts = std::clamp<std::size_t>(options.max_concepts, 1, 50000);
    const auto min_languages = std::clamp<std::size_t>(options.min_distinct_languages, 2, 64);

    // A concept key is deliberately lexical: matching names and compatible
    // declaration kinds create a candidate, not proof of semantic equivalence.
    std::map<std::string, CrossLanguageConcept> candidates;
    for (const auto& symbol : code.symbols) {
        const auto kind = canonical_kind(symbol.kind);
        const auto name = normalize_identifier(symbol.name);
        if (kind.empty() || name.empty() || symbol.language.empty()) {
            ++report.unmatched_symbols;
            continue;
        }

        ++report.comparable_symbols;
        const auto key = kind + ":" + name;
        auto [it, inserted] = candidates.try_emplace(key);
        auto& concept = it->second;
        if (inserted) {
            concept.key = key;
            concept.canonical_kind = kind;
        }
        concept.variants.push_back({
            symbol.language, symbol.name, symbol.file, symbol.signature, symbol.line
        });
    }

    for (auto& [key, concept] : candidates) {
        (void)key;
        std::set<std::string> languages;
        for (const auto& variant : concept.variants)
            languages.insert(variant.language);
        concept.languages.assign(languages.begin(), languages.end());

        if (concept.languages.size() >= min_languages) {
            ++report.cross_language_concepts;
            if (report.concepts.size() >= max_concepts) {
                report.truncated = true;
                continue;
            }
            report.concepts.push_back(std::move(concept));
        } else if (options.include_single_language_symbols) {
            if (report.concepts.size() >= max_concepts) {
                report.truncated = true;
                continue;
            }
            report.concepts.push_back(std::move(concept));
        }
    }

    if (report.cross_language_concepts == 0)
        report.diagnostics.emplace_back(
            "No cross-language symbol candidates found; analyze files from at least two supported languages.");
    report.diagnostics.emplace_back(
        "Matches are lexical candidates based on normalized names and compatible symbol kinds; semantic equivalence is not verified.");
    if (report.truncated)
        report.diagnostics.emplace_back("Concept output was truncated by the configured limit.");

    return report;
}

} // namespace nexcomp::research
