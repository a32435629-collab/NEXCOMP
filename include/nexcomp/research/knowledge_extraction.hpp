#pragma once

#include "nexcomp/core/knowledge_base.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class ClaimStatus { Unverified, Corroborated, Contradicted };

struct ClaimEvidence {
    int document_id{};
    std::string url;
    std::string title;
    std::string fetched_at;
};

struct ExtractedClaim {
    std::string text;
    std::string normalized;
    bool negated{false};
    ClaimStatus status{ClaimStatus::Unverified};
    double confidence{0.0};
    std::vector<ClaimEvidence> evidence;
};

struct CodeExample {
    std::string code;
    ClaimEvidence source;
};

struct TrainingExample {
    std::string input;
    std::string target;
    std::vector<ClaimEvidence> provenance;
};

struct KnowledgeExtractionReport {
    std::vector<ExtractedClaim> claims;
    std::vector<CodeExample> code_examples;
    std::vector<TrainingExample> training_examples;
    std::size_t corroborated{};
    std::size_t contradicted{};
    std::size_t unverified{};
};

class KnowledgeExtractionEngine {
public:
    explicit KnowledgeExtractionEngine(const KnowledgeBase& knowledge) noexcept;
    [[nodiscard]] KnowledgeExtractionReport run() const;

private:
    const KnowledgeBase& knowledge_;
};

} // namespace nexcomp::research
