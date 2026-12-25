#include "nexcomp/core/self_improvement.hpp"

#include "nexcomp/core/self_monitoring.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>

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

std::string candidate_key(const std::string& capability, const std::string& objective) {
    std::ostringstream out;
    out << "improvement/" << std::hex << hash_text(capability + "|" + objective);
    return out.str();
}

bool valid_score(double value) {
    return std::isfinite(value) && value >= 0.0 && value <= 1.0;
}

} // namespace

const char* to_string(ImprovementStatus status) noexcept {
    switch (status) {
    case ImprovementStatus::Proposed: return "proposed";
    case ImprovementStatus::Accepted: return "accepted";
    case ImprovementStatus::Rejected: return "rejected";
    case ImprovementStatus::Inconclusive: return "inconclusive";
    }
    return "unknown";
}

SelfImprovementReport SelfImprovementEngine::inspect(
    const std::string& objective,
    std::size_t maximum_memories,
    std::size_t maximum_candidates,
    bool persist) const {
    if (objective.size() > 4096 || maximum_memories == 0 ||
        maximum_memories > 1000 || maximum_candidates == 0 ||
        maximum_candidates > 32)
        throw std::invalid_argument("Self-improvement inspection limits are invalid");

    SelfImprovementReport report;
    report.objective = objective.empty()
        ? "Improve reliability, research quality and model evaluation"
        : objective;

    SelfMonitoringOptions monitor_options;
    monitor_options.max_records = maximum_memories;
    monitor_options.max_links = 4000;
    monitor_options.persist_report = false;
    const auto monitor = SelfMonitoringEngine(memory_).inspect(monitor_options);
    report.memories_examined = monitor.records_examined;
    report.low_confidence_records = monitor.low_confidence_records;
    report.truncated = monitor.truncated;

    const auto entries = memory_.list(maximum_memories);
    for (const auto& entry : entries) {
        if (entry.kind == "research_hypothesis") ++report.hypotheses;
        else if (entry.kind == "experiment_run") ++report.experiment_runs;
    }

    const auto add = [&](std::string capability, std::string proposal,
                         std::string rationale, double priority) {
        if (report.candidates.size() >= maximum_candidates) {
            report.truncated = true;
            return;
        }
        ImprovementCandidate item;
        item.capability = std::move(capability);
        item.proposal = std::move(proposal);
        item.rationale = std::move(rationale);
        item.priority = std::clamp(priority, 0.0, 1.0);
        item.id = candidate_key(item.capability, report.objective);
        item.evidence_key = "evidence-required/" + item.id;
        report.candidates.push_back(std::move(item));
    };

    if (report.low_confidence_records != 0) {
        add("knowledge-validation",
            "Add provenance-aware validation and revalidation coverage",
            std::to_string(report.low_confidence_records) +
                " low-confidence records were found in the inspected memory window.",
            0.96);
    }
    if (report.hypotheses == 0) {
        add("research-quality",
            "Generate falsifiable hypotheses for the current research objective",
            "No persisted hypotheses were found in the inspected memory window.",
            0.90);
    } else if (report.experiment_runs == 0) {
        add("experimental-validation",
            "Add controlled experiment coverage for persisted hypotheses",
            "Research hypotheses exist, but no experiment runs were found in the inspected window.",
            0.94);
    }
    if (report.experiment_runs != 0) {
        add("model-and-research-evaluation",
            "Benchmark candidate improvements against an unchanged baseline",
            "Recorded experiments exist; future changes should be compared with reproducible baselines.",
            0.82);
    }
    if (report.candidates.empty()) {
        add("system-reliability",
            "Expand regression coverage and retain reproducible evaluation baselines",
            "No immediate memory-quality gap was detected; maintain measurable regression protection.",
            0.65);
    }

    report.safeguards = {
        "Proposals do not modify source code, model weights, configuration or production state.",
        "A candidate is accepted only after finite, bounded measurements meet the configured sample and gain thresholds.",
        "Evidence must reference a persisted record when the policy requires it.",
        "Evaluation results are recommendations; promotion and deployment require a separate explicit action.",
        "A failed or inconclusive evaluation never overwrites the baseline."
    };

    if (persist) {
        for (const auto& candidate : report.candidates) {
            std::ostringstream content;
            content << "Capability: " << candidate.capability << '\n'
                    << "Proposal: " << candidate.proposal << '\n'
                    << "Rationale: " << candidate.rationale << '\n'
                    << "Priority: " << std::fixed << std::setprecision(3)
                    << candidate.priority << '\n'
                    << "Status: proposed\n"
                    << "Objective: " << report.objective;
            const bool saved = memory_.remember("improvement_candidate",
                candidate.id, content.str(), 1.0, "self-improvement-engine");
            report.persisted = report.persisted || saved;
        }
    }
    return report;
}

ImprovementCandidate SelfImprovementEngine::evaluate(
    const ImprovementCandidate& candidate,
    double baseline_score,
    double candidate_score,
    std::size_t samples,
    const ImprovementPolicy& policy) const {
    if (candidate.id.empty() || candidate.id.size() > 512 ||
        candidate.capability.empty() || candidate.capability.size() > 256 ||
        !valid_score(baseline_score) || !valid_score(candidate_score) ||
        policy.minimum_samples == 0 || policy.minimum_samples > 1000000 ||
        !std::isfinite(policy.minimum_relative_gain) ||
        policy.minimum_relative_gain < 0.0 || policy.minimum_relative_gain > 1.0 ||
        !std::isfinite(policy.maximum_regression) ||
        policy.maximum_regression < 0.0 || policy.maximum_regression > 1.0)
        throw std::invalid_argument("Self-improvement evaluation input is invalid");

    auto result = candidate;
    result.baseline_score = baseline_score;
    result.candidate_score = candidate_score;
    result.samples = samples;
    result.relative_gain = baseline_score > 0.0
        ? (candidate_score - baseline_score) / baseline_score
        : (candidate_score > 0.0 ? 1.0 : 0.0);
    result.status = ImprovementStatus::Inconclusive;
    result.diagnostic.clear();

    if (samples < policy.minimum_samples) {
        result.diagnostic = "Insufficient samples for a reliable comparison.";
        return result;
    }
    if (policy.require_evidence) {
        if (result.evidence_key.empty() || !memory_.find_by_key(result.evidence_key)) {
            result.diagnostic = "Required persisted evidence record was not found.";
            return result;
        }
    }
    if (result.relative_gain < -policy.maximum_regression) {
        result.status = ImprovementStatus::Rejected;
        result.diagnostic = "Candidate regressed beyond the permitted threshold.";
    } else if (result.relative_gain >= policy.minimum_relative_gain) {
        result.status = ImprovementStatus::Accepted;
        result.diagnostic = "Candidate met the minimum measured improvement threshold.";
    } else {
        result.status = ImprovementStatus::Rejected;
        result.diagnostic = "Candidate did not meet the minimum improvement threshold.";
    }
    return result;
}

ImprovementCandidate SelfImprovementEngine::record_evaluation(
    const ImprovementCandidate& candidate,
    double baseline_score,
    double candidate_score,
    std::size_t samples,
    const ImprovementPolicy& policy) const {
    auto result = evaluate(candidate, baseline_score, candidate_score, samples, policy);
    std::ostringstream content;
    content << "Capability: " << result.capability << '\n'
            << "Status: " << to_string(result.status) << '\n'
            << "Baseline score: " << std::setprecision(17) << result.baseline_score << '\n'
            << "Candidate score: " << result.candidate_score << '\n'
            << "Relative gain: " << result.relative_gain << '\n'
            << "Samples: " << result.samples << '\n'
            << "Evidence key: " << result.evidence_key << '\n'
            << "Diagnostic: " << result.diagnostic;
    const auto key = result.id + "/evaluation/" +
        std::to_string(memory_.stats().first + 1);
    (void)memory_.remember("improvement_evaluation", key, content.str(),
        result.status == ImprovementStatus::Accepted ? 1.0 : 0.5,
        "self-improvement-engine");
    (void)memory_.relate(result.id, "has_evaluation", key);
    return result;
}

} // namespace nexcomp
