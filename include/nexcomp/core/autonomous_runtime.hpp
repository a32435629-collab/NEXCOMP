#pragma once

#include "nexcomp/core/autonomous_planning.hpp"
#include "nexcomp/core/self_improvement.hpp"
#include "nexcomp/core/self_monitoring.hpp"
#include "nexcomp/research/research_intelligence.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp {

enum class RuntimePhaseStatus { Completed, Skipped, Failed };

struct RuntimePhase {
    std::string name;
    RuntimePhaseStatus status{RuntimePhaseStatus::Skipped};
    std::string summary;
};

struct AutonomousRuntimeOptions {
    std::string objective;
    std::size_t max_memories{500};
    std::size_t max_plan_tasks{16};
    std::size_t max_improvement_candidates{12};
    bool persist{true};
};

struct AutonomousRuntimeReport {
    std::string cycle_id;
    std::string objective;
    std::size_t memories_examined{};
    std::size_t low_confidence_records{};
    std::size_t planned_tasks{};
    std::size_t improvement_candidates{};
    std::size_t hypotheses_examined{};
    std::size_t experiment_runs{};
    std::size_t research_insights{};
    bool truncated{false};
    bool persisted{false};
    std::vector<RuntimePhase> phases;
    std::vector<std::string> next_actions;
    std::vector<std::string> safeguards;
    std::vector<std::string> diagnostics;
};

// Coordinates one bounded, auditable local cycle. This runtime does not
// execute external tasks, launch processes, mutate source/model artifacts,
// or treat unverified research content as established fact.
class AutonomousRuntimeEngine {
public:
    explicit AutonomousRuntimeEngine(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] AutonomousRuntimeReport run(
        const AutonomousRuntimeOptions& options = {}) const;

private:
    PersistentMemory& memory_;
};

[[nodiscard]] const char* to_string(RuntimePhaseStatus status) noexcept;

} // namespace nexcomp
