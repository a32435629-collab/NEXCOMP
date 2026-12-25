#include "nexcomp/research/semantic_language.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <set>
#include <string>
#include <utility>

namespace nexcomp::research {
namespace {

std::string normalize(std::string value) {
    std::string result;
    result.reserve(value.size());
    for (unsigned char ch : value) {
        if (std::isalnum(ch))
            result.push_back(static_cast<char>(std::tolower(ch)));
    }
    return result;
}

std::vector<std::string> categories(const LanguageProfile& profile) {
    std::set<std::string> unique;
    for (const auto& construct : profile.constructs) {
        const auto category = normalize(construct.category);
        if (!category.empty()) unique.insert(category);
    }
    return {unique.begin(), unique.end()};
}

std::vector<std::string> features(const LanguageProfile& profile) {
    std::vector<std::string> result;
    const auto add = [&result](const std::string& value) {
        if (!value.empty()) result.push_back(value);
    };
    add("paradigm:" + profile.paradigm);
    add("type-system:" + profile.type_system);
    add("memory-model:" + profile.memory_model);
    add("execution-model:" + profile.execution_model);
    for (const auto& construct : profile.constructs)
        result.push_back("construct:" + construct.category + ":" + construct.description);
    return result;
}

std::string category_list(const std::vector<std::string>& values) {
    std::string result;
    for (const auto& value : values) {
        if (!result.empty()) result += ", ";
        result += value;
    }
    return result;
}

LanguageDimensionAnalysis compare_dimension(
    LanguageDimension dimension,
    const std::string& left,
    const std::string& right,
    const std::string& label) {
    LanguageDimensionAnalysis result;
    result.dimension = dimension;
    result.left_summary = left;
    result.right_summary = right;
    result.materially_different = normalize(left) != normalize(right);
    result.interpretation = result.materially_different
        ? label + " differs in the curated language profiles; inspect the descriptions before drawing implementation-level conclusions."
        : label + " is described identically in the curated profiles.";
    return result;
}

} // namespace

SemanticLanguageEngine::SemanticLanguageEngine(LanguageKnowledgeEngine knowledge)
    : knowledge_(std::move(knowledge)) {}

LanguageSemanticReport SemanticLanguageEngine::analyze(const std::string& language) const {
    LanguageSemanticReport report;
    if (!knowledge_.resolve(language, report.profile)) {
        report.diagnostics.emplace_back("Language is not present in the curated language catalog.");
        return report;
    }
    report.recognized = true;
    report.capability_categories = categories(report.profile);
    report.semantic_features = features(report.profile);
    report.diagnostics.emplace_back(
        "Analysis is based on curated profile metadata; it is not compiler-grade semantic analysis of source code.");
    return report;
}

LanguageComparisonReport SemanticLanguageEngine::compare(
    const std::string& left, const std::string& right) const {
    LanguageComparisonReport report;
    if (!knowledge_.resolve(left, report.left)) {
        report.diagnostics.emplace_back("Unknown left-hand language: " + left);
        return report;
    }
    if (!knowledge_.resolve(right, report.right)) {
        report.diagnostics.emplace_back("Unknown right-hand language: " + right);
        return report;
    }
    report.recognized = true;

    report.dimensions.push_back(compare_dimension(
        LanguageDimension::Paradigm, report.left.paradigm, report.right.paradigm, "Programming paradigm"));
    report.dimensions.push_back(compare_dimension(
        LanguageDimension::TypeSystem, report.left.type_system, report.right.type_system, "Type system"));
    report.dimensions.push_back(compare_dimension(
        LanguageDimension::MemoryModel, report.left.memory_model, report.right.memory_model, "Memory model"));
    report.dimensions.push_back(compare_dimension(
        LanguageDimension::ExecutionModel, report.left.execution_model, report.right.execution_model, "Execution model"));

    for (const auto& dimension : report.dimensions)
        if (dimension.materially_different) ++report.differing_dimensions;

    const auto left_categories = categories(report.left);
    const auto right_categories = categories(report.right);
    std::set<std::string> left_set(left_categories.begin(), left_categories.end());
    std::set<std::string> right_set(right_categories.begin(), right_categories.end());
    std::set_intersection(left_set.begin(), left_set.end(), right_set.begin(), right_set.end(),
        std::back_inserter(report.shared_construct_categories));
    std::set_difference(left_set.begin(), left_set.end(), right_set.begin(), right_set.end(),
        std::back_inserter(report.left_only_construct_categories));
    std::set_difference(right_set.begin(), right_set.end(), left_set.begin(), left_set.end(),
        std::back_inserter(report.right_only_construct_categories));

    report.dimensions.push_back(compare_dimension(
        LanguageDimension::Constructs,
        category_list(left_categories), category_list(right_categories),
        "Recognized construct categories"));
    if (report.dimensions.back().materially_different) ++report.differing_dimensions;
    report.diagnostics.emplace_back(
        "Comparison is a profile-level heuristic: equal category labels do not prove equal semantics, and textual differences do not quantify runtime behavior.");
    return report;
}

const char* language_dimension_name(LanguageDimension dimension) noexcept {
    switch (dimension) {
    case LanguageDimension::Paradigm: return "Paradigm";
    case LanguageDimension::TypeSystem: return "Type system";
    case LanguageDimension::MemoryModel: return "Memory model";
    case LanguageDimension::ExecutionModel: return "Execution model";
    case LanguageDimension::Constructs: return "Construct categories";
    }
    return "Unknown";
}

} // namespace nexcomp::research
