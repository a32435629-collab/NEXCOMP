#include "nexcomp/research/experiment_engine.hpp"

#include <cassert>
#include <filesystem>
#include <stdexcept>

int main() {
    using namespace nexcomp;
    using namespace nexcomp::research;

    const auto path = std::filesystem::temp_directory_path() /
        "nexcomp_experiment_engine_test.db";
    std::error_code ignored;
    std::filesystem::remove(path, ignored);

    {
        PersistentMemory memory(path.string());
        Hypothesis hypothesis;
        hypothesis.id = "hypothesis/experiment-test";
        hypothesis.statement = "A controlled compiler experiment meets its criteria.";

        ExperimentDefinition first{
            "exp/optimization-on", hypothesis.id, "Optimization enabled",
            "Compile the fixed fixture with optimization enabled.",
            "The executable returns the expected checksum.",
            "fixture=v1; optimization=on", 0.9
        };
        ExperimentDefinition second{
            "exp/optimization-off", hypothesis.id, "Optimization disabled",
            "Compile the same fixed fixture without optimization.",
            "The executable returns the expected checksum.",
            "fixture=v1; optimization=off", 0.9
        };

        ExperimentEngine engine(memory);
        bool runner_called = false;
        const auto reports = engine.run(hypothesis, {first, second},
            [&](const ExperimentDefinition& definition, std::uint64_t timeout) {
                runner_called = true;
                assert(timeout == 5000);
                ExperimentExecution result;
                result.completed = true;
                result.acceptance_criteria_met = definition.id == "exp/optimization-on";
                result.exit_code = result.acceptance_criteria_met ? 0 : 1;
                result.output = "checksum=9";
                result.environment = "test-runner; compiler=fake";
                result.duration_ms = 12;
                return result;
            }, ExperimentLimits{2, 128, 5000});

        assert(runner_called);
        assert(reports.size() == 2);
        assert(reports[0].status == ExperimentStatus::Completed);
        assert(reports[0].evidence_recorded);
        assert(reports[1].status == ExperimentStatus::Completed);
        assert(!reports[1].acceptance_criteria_met);
        assert(reports[1].evidence_recorded);
        assert(reports[0].input_fingerprint != reports[1].input_fingerprint);
        assert(memory.find_by_key(reports[0].run_id).has_value());
        assert(memory.related(hypothesis.id).size() == 4);
        assert(hypothesis.evidence.size() == 2);

        auto timeout_hypothesis = hypothesis;
        timeout_hypothesis.id = "hypothesis/timeout";
        timeout_hypothesis.statement = "A timeout is not evidence.";
        auto timeout_experiment = first;
        timeout_experiment.hypothesis_id = timeout_hypothesis.id;
        const auto timeout_reports = engine.run(timeout_hypothesis, {timeout_experiment},
            [](const ExperimentDefinition&, std::uint64_t) {
                ExperimentExecution result;
                result.completed = true;
                result.acceptance_criteria_met = true;
                result.duration_ms = 6000;
                return result;
            }, ExperimentLimits{1, 128, 5000});
        assert(timeout_reports.front().status == ExperimentStatus::TimedOut);
        assert(!timeout_reports.front().evidence_recorded);
        assert(timeout_hypothesis.evidence.size() == 2);

        auto failed_hypothesis = timeout_hypothesis;
        auto failed_experiment = timeout_experiment;
        failed_experiment.id = "exp/runner-failure";
        const auto failed = engine.run(failed_hypothesis, {failed_experiment},
            [](const ExperimentDefinition&, std::uint64_t) -> ExperimentExecution {
                throw std::runtime_error("simulated runner failure");
            });
        assert(failed.front().status == ExperimentStatus::Failed);
        assert(!failed.front().evidence_recorded);

        bool rejected = false;
        try {
            (void)engine.run(hypothesis, {first, second},
                [](const ExperimentDefinition&, std::uint64_t) { return ExperimentExecution{}; },
                ExperimentLimits{1, 128, 5000});
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            (void)engine.run(hypothesis, {first}, {},
                ExperimentLimits{1, 128, 5000});
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }

    std::filesystem::remove(path, ignored);
    std::filesystem::remove(path.string() + "-wal", ignored);
    std::filesystem::remove(path.string() + "-shm", ignored);
    return 0;
}
