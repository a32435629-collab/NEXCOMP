#include "nexcomp/core/autonomous_planning.hpp"

#include "nexcomp/core/self_monitoring.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace nexcomp {
namespace {

std::uint64_t hash_text(const std::string& value) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char ch : value) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string extract_objective(const std::string& content) {
    constexpr const char* marker = "Objective: ";
    const auto position = content.find(marker);
    if (position == std::string::npos) return {};
    const auto start = position + std::char_traits<char>::length(marker);
    const auto end = content.find('\n', start);
    return content.substr(start, end == std::string::npos ? end : end - start);
}

} // namespace

const char* to_string(PlanningAction action) noexcept {
    switch (action) {
    case PlanningAction::InspectState: return "inspect_state";
    case PlanningAction::AdvanceObjective: return "advance_objective";
    case PlanningAction::ValidateKnowledge: return "validate_knowledge";
    case PlanningAction::ContinueResearch: return "continue_research";
    case PlanningAction::TestHypotheses: return "test_hypotheses";
    case PlanningAction::DesignExperiments: return "design_experiments";
    case PlanningAction::ConsolidateFindings: return "consolidate_findings";
    case PlanningAction::EvaluateModels: return "evaluate_models";
    case PlanningAction::Reassess: return "reassess";
    }
    return "unknown";
}

AutonomousPlan AutonomousPlanningEngine::plan(
    const AutonomousPlanningOptions& options) const {
    return build(options, {});
}

AutonomousPlan AutonomousPlanningEngine::replan(
    const std::string& previous_plan_key,
    const AutonomousPlanningOptions& options) const {
    if (previous_plan_key.empty() || previous_plan_key.size() > 512)
        throw std::invalid_argument("Previous plan key is invalid");
    const auto previous = memory_.find_by_key(previous_plan_key);
    if (!previous || previous->kind != "autonomous_plan")
        throw std::invalid_argument("Previous autonomous plan was not found");

    auto revised = options;
    if (revised.objective.empty())
        revised.objective = extract_objective(previous->content);
    if (revised.objective.empty())
        throw std::invalid_argument("Previous plan does not contain an objective");
    return build(revised, previous_plan_key);
}

AutonomousPlan AutonomousPlanningEngine::build(
    const AutonomousPlanningOptions& options,
    const std::string& previous_plan_key) const {
    if (options.max_tasks == 0 || options.max_tasks > 64 ||
        options.max_memories == 0 || options.max_memories > 1000 ||
        options.objective.size() > 4096)
        throw std::invalid_argument("Autonomous planning limits or objective are invalid");

    AutonomousPlan report;
    report.objective = options.objective.empty()
        ? "Improve NEXCOMP using its current research and system state"
        : options.objective;
    report.previous_plan_key = previous_plan_key;

    SelfMonitoringOptions monitor_options;
    monitor_options.max_records = std::min<std::size_t>(options.max_memories, 10000);
    monitor_options.max_links = 4000;
    monitor_options.persist_report = false;
    const auto monitor = SelfMonitoringEngine(memory_).inspect(monitor_options);
    report.memories_examined = monitor.records_examined;
    report.low_confidence_records = monitor.low_confidence_records;
    report.truncated = monitor.truncated;

    const auto records = memory_.list(options.max_memories);
    std::size_t proposed_hypotheses = 0;
    std::size_t inconclusive_hypotheses = 0;
    for (const auto& entry : records) {
        if (entry.kind == "research_hypothesis") {
            ++report.hypotheses;
            if (entry.content.find("proposed") != std::string::npos)
                ++proposed_hypotheses;
            if (entry.content.find("inconclusive") != std::string::npos)
                ++inconclusive_hypotheses;
        } else if (entry.kind == "experiment_run") {
            ++report.experiment_runs;
        } else if (entry.kind == "research_insight") {
            ++report.research_insights;
        }
    }

    std::ostringstream fingerprint;
    fingerprint << report.objective << '|' << report.memories_examined << '|'
                << report.low_confidence_records << '|' << report.hypotheses << '|'
                << report.experiment_runs << '|' << report.research_insights << '|'
                << (records.empty() ? std::string{} : records.front().updated_at) << '|'
                << (records.empty() ? std::string{} : records.front().key)
                << '|' << previous_plan_key;
    std::ostringstream key;
    key << "autonomous-plan/" << std::hex << hash_text(fingerprint.str());
    report.plan_key = key.str();

    const auto add_task = [&](PlanningAction action, std::string title,
                              std::string rationale, double priority,
                              std::vector<std::size_t> dependencies = {},
                              bool external = false) {
        if (report.tasks.size() >= options.max_tasks) {
            report.truncated = true;
            return std::size_t{0};
        }
        PlannedTask task;
        task.id = report.tasks.size() + 1;
        task.action = action;
        task.title = std::move(title);
        task.rationale = std::move(rationale);
        task.priority = std::clamp(priority, 0.0, 1.0);
        task.dependencies = std::move(dependencies);
        task.requires_external_access = external;
        report.tasks.push_back(std::move(task));
        return report.tasks.back().id;
    };

    const auto inspect_id = add_task(
        PlanningAction::InspectState,
        "Inspect current knowledge, research progress and system health",
        "Establish a fresh bounded baseline before selecting follow-up work.",
        1.0);

    std::size_t objective_id = 0;
    if (!options.objective.empty()) {
        objective_id = add_task(
            PlanningAction::AdvanceObjective,
            "Advance objective: " + options.objective,
            "Translate the requested objective into an auditable next action.",
            0.96, inspect_id ? std::vector<std::size_t>{inspect_id} : std::vector<std::size_t>{});
    }

    const auto state_dependency = objective_id ? objective_id : inspect_id;
    const std::vector<std::size_t> state_deps =
        state_dependency ? std::vector<std::size_t>{state_dependency} : std::vector<std::size_t>{};

    if (report.low_confidence_records != 0) {
        add_task(PlanningAction::ValidateKnowledge,
            "Revalidate low-confidence knowledge records",
            "The latest memory audit found " +
                std::to_string(report.low_confidence_records) +
                " low-confidence records; inspect their provenance before reuse.",
            0.94, state_deps);
    }
    if (monitor.orphan_links != 0 || monitor.truncated) {
        add_task(PlanningAction::InspectState,
            "Review memory-integrity warnings and inspection limits",
            "The memory audit reported incomplete coverage or relationships outside its inspected window.",
            0.92, state_deps);
    }

    if (report.hypotheses == 0) {
        add_task(PlanningAction::ContinueResearch,
            "Select a research question and generate falsifiable hypotheses",
            "No research hypotheses were found in the inspected memory window.",
            0.86, state_deps, true);
    } else if (proposed_hypotheses != 0 || inconclusive_hypotheses != 0) {
        add_task(PlanningAction::TestHypotheses,
            "Review proposed and inconclusive hypotheses",
            "Persisted research contains hypotheses that need additional discriminating evidence.",
            0.91, state_deps, true);
    }

    if (report.hypotheses != 0 && report.experiment_runs == 0) {
        add_task(PlanningAction::DesignExperiments,
            "Design controlled experiments for existing hypotheses",
            "Hypotheses exist but no experiment runs were found in the inspected memory window.",
            0.89, state_deps);
    }

    if (report.research_insights != 0) {
        add_task(PlanningAction::ConsolidateFindings,
            "Reconcile the latest research synthesis with its source evidence",
            "Existing research insights should be checked against current supporting and refuting records.",
            0.78, state_deps);
    } else {
        add_task(PlanningAction::ContinueResearch,
            "Build an initial evidence-backed research synthesis",
            "No persisted research synthesis was found; consolidate validated findings when available.",
            0.72, state_deps);
    }

    add_task(PlanningAction::EvaluateModels,
        "Review model evaluation coverage and capability gaps",
        "Check whether registered model versions have current, independent benchmark evidence.",
        0.66, state_deps);

    add_task(PlanningAction::Reassess,
        "Reassess priorities after completing the planned work",
        "Refresh system monitoring and research state; create a revised plan from new evidence.",
        0.60, report.tasks.empty() ? std::vector<std::size_t>{} :
            std::vector<std::size_t>{report.tasks.back().id});

    if (report.truncated)
        report.diagnostics.push_back("The task limit or memory inspection bound was reached; this plan is partial.");
    if (monitor.truncated)
        report.diagnostics.push_back("System-state inspection was bounded; repeat with a larger memory limit for a complete view.");
    if (report.tasks.empty())
        report.diagnostics.push_back("No tasks could be generated within the configured limit.");

    if (options.persist) {
        std::ostringstream content;
        content << "Objective: " << report.objective << '\n'
                << "Tasks: " << report.tasks.size() << '\n'
                << "Memories examined: " << report.memories_examined << '\n'
                << "Previous plan: " << report.previous_plan_key;
        report.persisted = memory_.remember(
            "autonomous_plan", report.plan_key, content.str(), 1.0,
            "autonomous-planning:system-state-and-research-memory");
        if (!previous_plan_key.empty())
            (void)memory_.relate(report.plan_key, "supersedes", previous_plan_key);

        for (const auto& task : report.tasks) {
            const auto task_key = report.plan_key + "/task/" + std::to_string(task.id);
            std::ostringstream task_content;
            task_content << "Action: " << to_string(task.action) << '\n'
                         << "Title: " << task.title << '\n'
                         << "Rationale: " << task.rationale << '\n'
                         << "Priority: " << std::fixed << std::setprecision(3)
                         << task.priority << '\n'
                         << "Requires external access: "
                         << (task.requires_external_access ? "yes" : "no") << '\n'
                         << "Status: planned";
            (void)memory_.remember("autonomous_task", task_key,
                task_content.str(), 1.0, "autonomous-plan:" + report.plan_key);
            (void)memory_.relate(report.plan_key, "contains_task", task_key);
            for (const auto dependency : task.dependencies) {
                const auto dependency_key = report.plan_key + "/task/" +
                    std::to_string(dependency);
                (void)memory_.relate(task_key, "depends_on", dependency_key);
            }
        }
    }
    return report;
}

} // namespace nexcomp
