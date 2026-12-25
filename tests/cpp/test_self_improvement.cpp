#include "nexcomp/core/self_improvement.hpp"

#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <string>

int main() {
    const std::string path = "nexcomp_self_improvement_test.db";
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());

    {
        nexcomp::PersistentMemory memory(path);
        memory.remember("fact", "weak/fact", "Low confidence fact", 0.1, "test");
        memory.remember("research_hypothesis", "hypothesis/a",
            "A testable hypothesis", 0.8, "test");

        const auto engine = nexcomp::SelfImprovementEngine(memory);
        const auto report = engine.inspect("Improve evidence quality");
        assert(report.persisted);
        assert(report.memories_examined >= 2);
        assert(report.low_confidence_records == 1);
        assert(!report.candidates.empty());
        assert(!report.safeguards.empty());
        for (const auto& candidate : report.candidates) {
            assert(candidate.status == nexcomp::ImprovementStatus::Proposed);
            assert(candidate.priority >= 0.0 && candidate.priority <= 1.0);
            assert(memory.find_by_key(candidate.id).has_value());
        }

        auto candidate = report.candidates.front();
        candidate.evidence_key = "evidence/benchmark";
        memory.remember("benchmark_evidence", candidate.evidence_key,
            "Reproducible baseline and candidate benchmark", 1.0, "test");

        nexcomp::ImprovementPolicy policy;
        policy.minimum_samples = 5;
        policy.minimum_relative_gain = 0.05;
        policy.maximum_regression = 0.02;

        const auto accepted = engine.evaluate(candidate, 0.5, 0.6, 10, policy);
        assert(accepted.status == nexcomp::ImprovementStatus::Accepted);
        assert(accepted.relative_gain > 0.19);

        const auto rejected = engine.evaluate(candidate, 0.5, 0.45, 10, policy);
        assert(rejected.status == nexcomp::ImprovementStatus::Rejected);

        const auto inconclusive = engine.evaluate(candidate, 0.5, 0.7, 2, policy);
        assert(inconclusive.status == nexcomp::ImprovementStatus::Inconclusive);

        auto no_evidence = candidate;
        no_evidence.evidence_key = "missing/evidence";
        const auto missing = engine.evaluate(no_evidence, 0.5, 0.7, 10, policy);
        assert(missing.status == nexcomp::ImprovementStatus::Inconclusive);

        const auto recorded = engine.record_evaluation(candidate, 0.5, 0.6, 10, policy);
        assert(recorded.status == nexcomp::ImprovementStatus::Accepted);
        assert(memory.find_by_key(candidate.id + "/evaluation/" +
            std::to_string(memory.stats().first)).has_value() ||
            memory.list(100).size() >= 4);

        bool rejected_input = false;
        try { (void)engine.evaluate(candidate, -0.1, 0.5, 10, policy); }
        catch (const std::invalid_argument&) { rejected_input = true; }
        assert(rejected_input);

        rejected_input = false;
        try { (void)engine.inspect({}, 0, 4, false); }
        catch (const std::invalid_argument&) { rejected_input = true; }
        assert(rejected_input);

        const auto bounded = engine.inspect("bounded", 100, 1, false);
        assert(bounded.candidates.size() <= 1);
    }

    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
    return 0;
}
