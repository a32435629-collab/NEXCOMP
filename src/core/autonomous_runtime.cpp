#include "nexcomp/core/autonomous_runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <stdexcept>

namespace nexcomp {
namespace {

std::string make_cycle_id(const std::string& objective,
                          std::size_t record_count,
                          std::size_t link_count) {
    std::uint64_t hash = 14695981039346656037ull;
    const auto input = objective + "|" + std::to_string(record_count) +
                       "|" + std::to_string(link_count);
    for (const unsigned char ch : input) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    std::ostringstream out;
    out << "runtime-cycle/" << std::hex << hash;
    return out.str();
}

} // namespace

const char* to_string(RuntimePhaseStatus status) noexcept {
    switch (status) {
    case RuntimePhaseStatus::Completed: return "completed";
    case RuntimePhaseStatus::Skipped: return "skipped";
    case RuntimePhaseStatus::Failed: return "failed";
    }
    return "unknown";
}

AutonomousRuntimeReport AutonomousRuntimeEngine::run(
    const AutonomousRuntimeOptions& options) const {
    if (options.objective.size() > 4096 || options.max_memories == 0 ||
        options.max_memories > 1000 || options.max_plan_tasks == 0 ||
        options.max_plan_tasks > 64 || options.max_improvement_candidates == 0 ||
        options.max_improvement_candidates > 32)
        throw std::invalid_argument("Autonomous runtime limits or objective are invalid");

    AutonomousRuntimeReport report;
    report.objective = options.objective.empty()
        ? "Improve NEXCOMP reliability, research quality and model capabilities"
        : options.objective;

    const auto initial_stats = memory_.stats();
    report.cycle_id = make_cycle_id(report.objective, initial_stats.first,
                                    initial_stats.second);

    try {
        SelfMonitoringOptions monitor_options;
        monitor_options.max_records = options.max_memories;
        monitor_options.max_links = std::min<std::size_t>(options.max_memories * 2, 4000);
        monitor_options.persist_report = false;
        const auto monitor = SelfMonitoringEngine(memory_).inspect(monitor_options);
        report.memories_examined = monitor.records_examined;
        report.low_confidence_records = monitor.low_confidence_records;
        report.truncated = monitor.truncated;
        report.phases.push_back({"self_monitoring", RuntimePhaseStatus::Completed,
            "Inspected " + std::to_string(monitor.records_examined) +
            " persistent records and " + std::to_string(monitor.links_examined) +
            " relationships."});
        for (const auto& recommendation : monitor.recommendations)
            report.next_actions.push_back(recommendation);
    } catch (const std::exception& error) {
        report.phases.push_back({"self_monitoring", RuntimePhaseStatus::Failed, error.what()});
        report.diagnostics.push_back(std::string("Self-monitoring failed: ") + error.what());
    }

    try {
        AutonomousPlanningOptions planning_options;
        planning_options.objective = report.objective;
        planning_options.max_tasks = options.max_plan_tasks;
        planning_options.max_memories = options.max_memories;
        planning_options.persist = options.persist;
        const auto plan = AutonomousPlanningEngine(memory_).plan(planning_options);
        report.planned_tasks = plan.tasks.size();
        report.truncated = report.truncated || plan.truncated;
        report.phases.push_back({"planning", RuntimePhaseStatus::Completed,
            "Generated " + std::to_string(plan.tasks.size()) +
            " bounded tasks; plan key: " + plan.plan_key});
        for (const auto& task : plan.tasks) {
            report.next_actions.push_back(task.title + " (priority " +
                std::to_string(task.priority) + ")");
        }
        for (const auto& diagnostic : plan.diagnostics)
            report.diagnostics.push_back(diagnostic);
    } catch (const std::exception& error) {
        report.phases.push_back({"planning", RuntimePhaseStatus::Failed, error.what()});
        report.diagnostics.push_back(std::string("Planning failed: ") + error.what());
    }

    try {
        const auto improvements = SelfImprovementEngine(memory_).inspect(
            report.objective, options.max_memories,
            options.max_improvement_candidates, options.persist);
        report.improvement_candidates = improvements.candidates.size();
        report.truncated = report.truncated || improvements.truncated;
        report.phases.push_back({"improvement_analysis", RuntimePhaseStatus::Completed,
            "Identified " + std::to_string(improvements.candidates.size()) +
            " improvement proposals; none were applied."});
        for (const auto& candidate : improvements.candidates)
            report.next_actions.push_back(candidate.proposal);
        for (const auto& safeguard : improvements.safeguards)
            report.safeguards.push_back(safeguard);
    } catch (const std::exception& error) {
        report.phases.push_back({"improvement_analysis", RuntimePhaseStatus::Failed, error.what()});
        report.diagnostics.push_back(std::string("Improvement analysis failed: ") + error.what());
    }

    try {
        research::ResearchIntelligenceOptions research_options;
        research_options.max_memories = options.max_memories;
        research_options.persist = options.persist;
        const auto research = research::ResearchIntelligence(memory_).analyze(
            report.objective, research_options);
        report.hypotheses_examined = research.hypotheses_examined;
        for (const auto& entry : memory_.list(options.max_memories)) {
            if (entry.kind == "experiment_run") ++report.experiment_runs;
        }
        report.research_insights = research.recurring_patterns.size();
        report.truncated = report.truncated || research.truncated;
        report.phases.push_back({"research_synthesis", RuntimePhaseStatus::Completed,
            "Reviewed " + std::to_string(research.hypotheses_examined) +
            " hypotheses and " + std::to_string(research.evidence_examined) +
            " evidence records."});
        for (const auto& recommendation : research.recommendations)
            report.next_actions.push_back(recommendation);
        for (const auto& diagnostic : research.diagnostics)
            report.diagnostics.push_back(diagnostic);
    } catch (const std::exception& error) {
        report.phases.push_back({"research_synthesis", RuntimePhaseStatus::Failed, error.what()});
        report.diagnostics.push_back(std::string("Research synthesis failed: ") + error.what());
    }

    report.safeguards.push_back(
        "This cycle only inspects, plans and records; it does not execute planned tasks.");
    report.safeguards.push_back(
        "No downloaded or untrusted code is executed and no network crawl is started implicitly.");
    report.safeguards.push_back(
        "Source files, model weights and production configuration are never modified by this runtime.");
    report.safeguards.push_back(
        "Evidence provenance and experiment outcomes remain explicit; lexical synthesis is not proof.");

    const bool any_failed = std::any_of(report.phases.begin(), report.phases.end(),
        [](const RuntimePhase& phase) { return phase.status == RuntimePhaseStatus::Failed; });
    if (options.persist) {
        std::ostringstream content;
        content << "Objective: " << report.objective << '\n'
                << "Cycle: " << report.cycle_id << '\n'
                << "Memories examined: " << report.memories_examined << '\n'
                << "Low-confidence records: " << report.low_confidence_records << '\n'
                << "Planned tasks: " << report.planned_tasks << '\n'
                << "Improvement candidates: " << report.improvement_candidates << '\n'
                << "Hypotheses examined: " << report.hypotheses_examined << '\n'
                << "Evidence examined: " << report.experiment_runs << '\n'
                << "Research patterns: " << report.research_insights << '\n'
                << "Truncated: " << (report.truncated ? "yes" : "no") << '\n'
                << "Partial failure: " << (any_failed ? "yes" : "no");
        report.persisted = memory_.remember("autonomous_runtime_cycle",
            report.cycle_id, content.str(), any_failed ? 0.6 : 1.0,
            "autonomous-runtime");
    }
    return report;
}

} // namespace nexcomp
