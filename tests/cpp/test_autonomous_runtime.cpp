#include "nexcomp/core/autonomous_runtime.hpp"

#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <string>

int main() {
    const std::string path = "nexcomp_autonomous_runtime_test.db";
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());

    {
        nexcomp::PersistentMemory memory(path);
        memory.remember("research_hypothesis", "hypothesis/runtime",
            "A runtime cycle should preserve an auditable record", 0.9, "test");
        memory.remember("experiment_run", "experiment/runtime",
            "Completed controlled validation", 0.9, "test");
        memory.remember("fact", "weak/runtime",
            "A weakly supported fact", 0.1, "test");

        const auto engine = nexcomp::AutonomousRuntimeEngine(memory);
        nexcomp::AutonomousRuntimeOptions options;
        options.objective = "Improve autonomous research reliability";
        const auto report = engine.run(options);

        assert(!report.cycle_id.empty());
        assert(report.objective == options.objective);
        assert(report.memories_examined >= 3);
        assert(report.low_confidence_records >= 1);
        assert(!report.phases.empty());
        assert(report.planned_tasks > 0);
        assert(report.improvement_candidates > 0);
        assert(!report.safeguards.empty());
        assert(report.persisted);
        assert(memory.find_by_key(report.cycle_id).has_value());

        const auto repeated = engine.run(options);
        assert(!repeated.cycle_id.empty());
        assert(repeated.phases.size() == report.phases.size());

        bool invalid = false;
        try {
            auto bad = options;
            bad.max_memories = 0;
            (void)engine.run(bad);
        } catch (const std::invalid_argument&) {
            invalid = true;
        }
        assert(invalid);

        invalid = false;
        try {
            auto bad = options;
            bad.max_plan_tasks = 65;
            (void)engine.run(bad);
        } catch (const std::invalid_argument&) {
            invalid = true;
        }
        assert(invalid);
    }

    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
    return 0;
}
