#pragma once

#include "nexcomp/core/persistent_memory.hpp"
#include "nexcomp/research/autonomous_research_planner.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class HypothesisStatus { Proposed, Supported, Refuted, Inconclusive };
enum class EvidencePolarity { Supports, Refutes, Neutral };

struct HypothesisEvidence {
    EvidencePolarity polarity{EvidencePolarity::Neutral};
    std::string statement;
    std::string source;
    double confidence{1.0};
};

struct Hypothesis {
    std::string id;
    std::string statement;
    std::string rationale;
    std::string test_method;
    std::string expected_observation;
    double priority{};
    double supporting_weight{};
    double refuting_weight{};
    HypothesisStatus status{HypothesisStatus::Proposed};
    std::vector<HypothesisEvidence> evidence;
};

struct HypothesisOptions {
    std::size_t max_hypotheses{12};
    bool persist{true};
};

// Generates falsifiable research propositions from planner gaps and indexed
// evidence. It never treats retrieved text or source rankings as proof.
class HypothesisEngine {
public:
    explicit HypothesisEngine(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] std::vector<Hypothesis> generate(
        const ResearchPlan& plan, const HypothesisOptions& options = {}) const;

    // Adds provenance-backed evidence and recomputes the hypothesis status.
    // Evidence is recorded, not independently authenticated by this engine.
    void add_evidence(Hypothesis& hypothesis,
                     const HypothesisEvidence& evidence) const;

private:
    PersistentMemory& memory_;
};

[[nodiscard]] const char* to_string(HypothesisStatus status) noexcept;
[[nodiscard]] const char* to_string(EvidencePolarity polarity) noexcept;

} // namespace nexcomp::research
