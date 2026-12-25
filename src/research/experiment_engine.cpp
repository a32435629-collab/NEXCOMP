#include "nexcomp/research/experiment_engine.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace nexcomp::research {
namespace {

std::uint64_t hash_text(std::string_view value) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char ch : value) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string hex_hash(std::string_view value) {
    std::ostringstream out;
    out << std::hex << hash_text(value);
    return out.str();
}

std::string fingerprint(const ExperimentDefinition& item) {
    return hex_hash(item.id + "|" + item.hypothesis_id + "|" + item.title + "|" +
                    item.procedure + "|" + item.acceptance_criteria + "|" + item.inputs);
}

std::string serialize(const ExperimentReport& report,
                      const ExperimentDefinition& definition) {
    std::ostringstream out;
    out << "Experiment: " << definition.title << "\n"
        << "Procedure: " << definition.procedure << "\n"
        << "Acceptance criteria: " << definition.acceptance_criteria << "\n"
        << "Inputs: " << definition.inputs << "\n"
        << "Input fingerprint: " << report.input_fingerprint << "\n"
        << "Status: " << to_string(report.status) << "\n"
        << "Acceptance criteria met: " << (report.acceptance_criteria_met ? "yes" : "no") << "\n"
        << "Exit code: " << report.exit_code << "\n"
        << "Duration ms: " << report.duration_ms << "\n"
        << "Environment: " << report.environment << "\n"
        << "Output: " << report.output << "\n"
        << "Diagnostic: " << report.diagnostic;
    return out.str();
}

void persist_report(PersistentMemory& memory, const ExperimentReport& report,
                    const ExperimentDefinition& definition) {
    (void)memory.remember("experiment_run", report.run_id,
                          serialize(report, definition), 0.8,
                          "experiment-engine");
    (void)memory.relate(report.hypothesis_id, "tested_by", report.run_id);
}

} // namespace

const char* to_string(ExperimentStatus status) noexcept {
    switch (status) {
        case ExperimentStatus::Completed: return "completed";
        case ExperimentStatus::Inconclusive: return "inconclusive";
        case ExperimentStatus::Failed: return "failed";
        case ExperimentStatus::TimedOut: return "timed_out";
    }
    return "unknown";
}

std::vector<ExperimentReport> ExperimentEngine::run(
    Hypothesis& hypothesis, const std::vector<ExperimentDefinition>& experiments,
    const ExperimentRunner& runner, const ExperimentLimits& limits) const {
    if (hypothesis.id.empty() || hypothesis.statement.empty())
        throw std::invalid_argument("A valid hypothesis is required");
    if (!runner)
        throw std::invalid_argument("An explicit trusted experiment runner is required");
    if (limits.max_runs == 0 || limits.max_runs > 64 ||
        limits.max_output_bytes == 0 || limits.max_output_bytes > 1024 * 1024 ||
        limits.max_duration_ms == 0 || limits.max_duration_ms > 300'000)
        throw std::invalid_argument("Experiment limits are outside the allowed bounds");
    if (experiments.size() > limits.max_runs)
        throw std::invalid_argument("Experiment count exceeds max_runs");

    // Ensure relationship endpoints exist even when the caller supplied
    // an in-memory hypothesis instead of one produced by HypothesisEngine.
    (void)memory_.remember("research_hypothesis", hypothesis.id,
        "Statement: " + hypothesis.statement, 0.8, "experiment-engine");

    std::vector<ExperimentReport> reports;
    reports.reserve(experiments.size());
    const auto base_sequence = memory_.stats().first;
    std::size_t sequence = 0;
    for (const auto& definition : experiments) {
        if (definition.id.empty() || definition.id.size() > 256 ||
            definition.hypothesis_id != hypothesis.id ||
            definition.title.empty() || definition.procedure.empty() ||
            definition.acceptance_criteria.empty() || definition.inputs.empty() ||
            definition.title.size() > 16 * 1024 ||
            definition.procedure.size() > 16 * 1024 ||
            definition.acceptance_criteria.size() > 16 * 1024 ||
            definition.inputs.size() > 16 * 1024)
            throw std::invalid_argument("Experiment definition is incomplete, oversized, or targets another hypothesis");
        if (!std::isfinite(definition.evidence_confidence) ||
            definition.evidence_confidence <= 0.0 ||
            definition.evidence_confidence > 1.0)
            throw std::invalid_argument("Experiment evidence confidence must be in (0, 1]");

        ExperimentReport report;
        report.experiment_id = definition.id;
        report.hypothesis_id = hypothesis.id;
        report.input_fingerprint = fingerprint(definition);
        report.run_id = "experiment-run/" +
            hex_hash(definition.id + "|" + report.input_fingerprint + "|" +
                     std::to_string(base_sequence + sequence++));
        try {
            auto execution = runner(definition, limits.max_duration_ms);
            report.exit_code = execution.exit_code;
            report.duration_ms = execution.duration_ms;
            report.output = std::move(execution.output);
            report.environment = std::move(execution.environment);
            report.diagnostic = std::move(execution.diagnostic);

            if (report.output.size() > limits.max_output_bytes) {
                report.output.resize(limits.max_output_bytes);
                report.diagnostic += " Output truncated at configured byte limit.";
            }

            if (execution.duration_ms > limits.max_duration_ms) {
                report.status = ExperimentStatus::TimedOut;
                report.diagnostic += " Runner exceeded the configured duration; runner-side cancellation is required.";
            } else if (!execution.completed) {
                report.status = ExperimentStatus::Failed;
                if (report.diagnostic.empty())
                    report.diagnostic = "Runner did not complete the experiment.";
            } else {
                report.status = ExperimentStatus::Completed;
                report.acceptance_criteria_met = execution.acceptance_criteria_met;
                const auto polarity = execution.acceptance_criteria_met
                    ? EvidencePolarity::Supports : EvidencePolarity::Refutes;
                std::string statement = "Experiment '" + definition.title +
                    "' " + (execution.acceptance_criteria_met
                        ? "met the acceptance criteria." : "did not meet the acceptance criteria.");
                if (!report.output.empty()) statement += " Observation: " + report.output;
                HypothesisEvidence evidence{polarity, std::move(statement),
                    report.run_id, definition.evidence_confidence};
                HypothesisEngine(memory_).add_evidence(hypothesis, evidence);
                report.evidence_recorded = true;
            }
        } catch (const std::exception& error) {
            report.status = ExperimentStatus::Failed;
            report.diagnostic = std::string("Runner error: ") + error.what();
        } catch (...) {
            report.status = ExperimentStatus::Failed;
            report.diagnostic = "Runner failed with an unknown exception.";
        }

        if (report.environment.size() > limits.max_output_bytes)
            report.environment.resize(limits.max_output_bytes);
        if (report.diagnostic.size() > limits.max_output_bytes)
            report.diagnostic.resize(limits.max_output_bytes);

        persist_report(memory_, report, definition);
        reports.push_back(std::move(report));
    }
    return reports;
}

} // namespace nexcomp::research
