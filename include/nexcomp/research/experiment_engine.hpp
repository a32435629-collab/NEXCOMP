#pragma once

#include "nexcomp/research/hypothesis_engine.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class ExperimentStatus { Completed, Inconclusive, Failed, TimedOut };

struct ExperimentDefinition {
    std::string id;
    std::string hypothesis_id;
    std::string title;
    std::string procedure;
    std::string acceptance_criteria;
    std::string inputs;
    double evidence_confidence{0.8};
};

struct ExperimentExecution {
    bool completed{false};
    bool acceptance_criteria_met{false};
    int exit_code{-1};
    std::string output;
    std::string environment;
    std::uint64_t duration_ms{};
    std::string diagnostic;
};

struct ExperimentLimits {
    std::size_t max_runs{8};
    std::size_t max_output_bytes{16 * 1024};
    std::uint64_t max_duration_ms{30'000};
};

struct ExperimentReport {
    std::string run_id;
    std::string experiment_id;
    std::string hypothesis_id;
    std::string input_fingerprint;
    ExperimentStatus status{ExperimentStatus::Failed};
    int exit_code{-1};
    std::uint64_t duration_ms{};
    std::string output;
    std::string environment;
    std::string diagnostic;
    bool acceptance_criteria_met{false};
    bool evidence_recorded{false};
};

using ExperimentRunner =
    std::function<ExperimentExecution(const ExperimentDefinition&,
                                      std::uint64_t max_duration_ms)>;

// Executes only caller-supplied, trusted in-process runners. There is no shell,
// process launcher, downloader, or implicit execution backend in this engine.
// A runner must enforce its own cancellation deadline; the engine also rejects
// results that report a duration beyond the configured limit.
class ExperimentEngine {
public:
    explicit ExperimentEngine(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] std::vector<ExperimentReport> run(
        Hypothesis& hypothesis,
        const std::vector<ExperimentDefinition>& experiments,
        const ExperimentRunner& runner,
        const ExperimentLimits& limits = {}) const;

private:
    PersistentMemory& memory_;
};

[[nodiscard]] const char* to_string(ExperimentStatus status) noexcept;

} // namespace nexcomp::research
