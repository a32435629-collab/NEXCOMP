#pragma once

#include "nexcomp/research/language_knowledge.hpp"

#include <string>
#include <vector>

namespace nexcomp::research {

enum class LanguageDimension {
    Paradigm,
    TypeSystem,
    MemoryModel,
    ExecutionModel,
    Constructs
};

struct LanguageDimensionAnalysis {
    LanguageDimension dimension{LanguageDimension::Paradigm};
    std::string left_summary;
    std::string right_summary;
    std::string interpretation;
    bool materially_different{false};
};

struct LanguageSemanticReport {
    LanguageProfile profile;
    std::vector<std::string> capability_categories;
    std::vector<std::string> semantic_features;
    std::vector<std::string> diagnostics;
    bool recognized{false};
};

struct LanguageComparisonReport {
    LanguageProfile left;
    LanguageProfile right;
    std::vector<LanguageDimensionAnalysis> dimensions;
    std::vector<std::string> shared_construct_categories;
    std::vector<std::string> left_only_construct_categories;
    std::vector<std::string> right_only_construct_categories;
    std::size_t differing_dimensions{};
    bool recognized{false};
    std::vector<std::string> diagnostics;
};

class SemanticLanguageEngine {
public:
    explicit SemanticLanguageEngine(const LanguageKnowledgeEngine& knowledge = LanguageKnowledgeEngine{});

    [[nodiscard]] LanguageSemanticReport analyze(const std::string& language) const;
    [[nodiscard]] LanguageComparisonReport compare(
        const std::string& left, const std::string& right) const;

private:
    const LanguageKnowledgeEngine& knowledge_;
};

[[nodiscard]] const char* language_dimension_name(LanguageDimension dimension) noexcept;

} // namespace nexcomp::research
