#pragma once

#include "nexcomp/research/architecture_analysis.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace nexcomp::research {

enum class SemanticSeverity { Info, Warning, Error };

struct SemanticFinding {
    SemanticSeverity severity{SemanticSeverity::Warning};
    std::string rule;
    std::string message;
    std::string primary_file;
    std::string related_file;
    std::size_t line{};
};

struct SemanticArchitectureOptions {
    std::vector<std::pair<std::string, std::string>> forbidden_layer_dependencies{
        {"public-api", "implementation"},
        {"public-api", "tests"},
        {"implementation", "tests"}
    };
    bool detect_duplicate_definitions{true};
    bool detect_signature_mismatches{true};
    std::size_t max_findings{1000};
};

struct SemanticArchitectureReport {
    std::vector<SemanticFinding> findings;
    std::size_t errors{};
    std::size_t warnings{};
    std::size_t info{};
    bool truncated{false};
};

class SemanticArchitectureAnalyzer {
public:
    [[nodiscard]] SemanticArchitectureReport analyze(
        const ArchitectureAnalysisReport& architecture,
        const CodeAnalysisReport& code,
        const SemanticArchitectureOptions& options = {}) const;
};

} // namespace nexcomp::research
