#pragma once

#include "nexcomp/core/persistent_memory.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp {

enum class ImprovementStatus { Proposed, Accepted, Rejected, Inconclusive };

struct ImprovementPolicy {
    std::size_t minimum_samples{10};
    double minimum_relative_gain{0.01};
    double maximum_regression{0.02};
    bool require_evidence{true};
};

struct ImprovementCandidate {
    std::string id;
    std::string capability;
    std::string proposal;
    std::string rationale;
    std::string evidence_key;
    double priority{};
    ImprovementStatus status{ImprovementStatus::Proposed};
    double baseline_score{};
    double candidate_score{};
    double relative_gain{};
    std::size_t samples{};
    std::string diagnostic;
};

struct SelfImprovementReport {
    std::string objective;
    std::size_t memories_examined{};
    std::size_t low_confidence_records{};
    std::size_t hypotheses{};
    std::size_t experiment_runs{};
    std::vector<ImprovementCandidate> candidates;
    std::vector<std::string> safeguards;
    bool truncated{false};
    bool persisted{false};
};

class SelfImprovementEngine {
public:
    explicit SelfImprovementEngine(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] SelfImprovementReport inspect(
        const std::string& objective = {},
        std::size_t maximum_memories = 1000,
        std::size_t maximum_candidates = 16,
        bool persist = true) const;

    [[nodiscard]] ImprovementCandidate evaluate(
        const ImprovementCandidate& candidate,
        double baseline_score,
        double candidate_score,
        std::size_t samples,
        const ImprovementPolicy& policy = {}) const;

    [[nodiscard]] ImprovementCandidate record_evaluation(
        const ImprovementCandidate& candidate,
        double baseline_score,
        double candidate_score,
        std::size_t samples,
        const ImprovementPolicy& policy = {}) const;

private:
    PersistentMemory& memory_;
};

[[nodiscard]] const char* to_string(ImprovementStatus status) noexcept;

} // namespace nexcomp
