#pragma once

#include "nexcomp/research/code_analysis.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class CodeIssueSeverity { Info, Warning, Error };

struct CodeIssue {
    CodeIssueSeverity severity{CodeIssueSeverity::Warning};
    std::string rule;
    std::string message;
    std::string file;
    std::string symbol;
    std::size_t line{};
};

struct DeepCodeIntelligenceOptions {
    std::size_t max_issues{2000};
    bool report_unresolved_calls{true};
    bool report_ambiguous_calls{true};
    bool report_unimplemented_declarations{true};
    bool report_conflicting_declarations{true};
};

struct DeepCodeIntelligenceReport {
    std::vector<CodeIssue> issues;
    std::size_t errors{};
    std::size_t warnings{};
    std::size_t info{};
    bool truncated{false};
};

class DeepCodeIntelligence {
public:
    [[nodiscard]] DeepCodeIntelligenceReport analyze(
        const CodeAnalysisReport& code,
        const DeepCodeIntelligenceOptions& options = {}) const;
};

} // namespace nexcomp::research
