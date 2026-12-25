#pragma once

#include "nexcomp/core/persistent_memory.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp {

enum class PlanningAction {
    InspectState,
    AdvanceObjective,
    ValidateKnowledge,
    ContinueResearch,
    TestHypotheses,
    DesignExperiments,
    ConsolidateFindings,
    EvaluateModels,
    Reassess
};

struct AutonomousPlanningOptions {
    std::string objective;
    std::size_t max_tasks{16};
    std::size_t max_memories{1000};
    bool persist{true};
};

struct PlannedTask {
    std::size_t id{};
    PlanningAction action{PlanningAction::InspectState};
    std::string title;
    std::string rationale;
    double priority{};
    std::vector<std::size_t> dependencies;
    bool requires_external_access{false};
};

struct AutonomousPlan {
    std::string objective;
    std::string plan_key;
    std::string previous_plan_key;
    std::size_t memories_examined{};
    std::size_t hypotheses{};
    std::size_t experiment_runs{};
    std::size_t research_insights{};
    std::size_t low_confidence_records{};
    bool truncated{false};
    bool persisted{false};
    std::vector<PlannedTask> tasks;
    std::vector<std::string> diagnostics;
};

// Produces bounded, dependency-ordered plans from observable system state.
// It records intentions only: it does not execute tasks or mutate source code.
class AutonomousPlanningEngine {
public:
    explicit AutonomousPlanningEngine(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] AutonomousPlan plan(
        const AutonomousPlanningOptions& options = {}) const;
    [[nodiscard]] AutonomousPlan replan(
        const std::string& previous_plan_key,
        const AutonomousPlanningOptions& options = {}) const;

private:
    [[nodiscard]] AutonomousPlan build(
        const AutonomousPlanningOptions& options,
        const std::string& previous_plan_key) const;

    PersistentMemory& memory_;
};

[[nodiscard]] const char* to_string(PlanningAction action) noexcept;

} // namespace nexcomp
