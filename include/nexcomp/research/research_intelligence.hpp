#pragma once

#include "nexcomp/core/persistent_memory.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

struct ResearchIntelligenceOptions {
    std::size_t max_memories{500};
    std::size_t max_patterns{12};
    std::size_t min_pattern_frequency{2};
    bool persist{true};
};

struct ResearchPattern {
    std::string term;
    std::size_t evidence_count{};
    std::vector<std::string> evidence_keys;
};

struct ResearchInsightReport {
    std::string objective;
    std::size_t memories_examined{};
    std::size_t hypotheses_examined{};
    std::size_t supported_hypotheses{};
    std::size_t refuted_hypotheses{};
    std::size_t inconclusive_hypotheses{};
    std::size_t proposed_hypotheses{};
    std::size_t evidence_examined{};
    std::size_t supporting_evidence{};
    std::size_t refuting_evidence{};
    std::size_t neutral_evidence{};
    std::size_t conflicting_hypotheses{};
    std::vector<ResearchPattern> recurring_patterns;
    std::vector<std::string> recommendations;
    std::vector<std::string> diagnostics;
    std::string insight_key;
    bool persisted{false};
    bool truncated{false};
};

// Deterministically synthesizes an auditable overview from persisted research
// records. It does not authenticate evidence or turn lexical patterns into facts.
class ResearchIntelligence {
public:
    explicit ResearchIntelligence(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] ResearchInsightReport analyze(
        const std::string& objective,
        const ResearchIntelligenceOptions& options = {}) const;

private:
    PersistentMemory& memory_;
};

} // namespace nexcomp::research
