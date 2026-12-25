#include "nexcomp/core/autonomous_planning.hpp"

#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <string>

int main() {
    const std::string path = "nexcomp_autonomous_planning_test.db";
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());

    {
        nexcomp::PersistentMemory memory(path);
        memory.remember("research_hypothesis", "hypothesis/a",
            "Status: proposed; compiler optimization may reduce generated code size", 0.7, "test");
        memory.remember("research_insight", "insight/a",
            "A synthesis of current compiler evidence", 0.9, "test");
        memory.remember("experiment_run", "experiment/a",
            "Status: completed", 0.8, "test");
        memory.remember("fact", "fact/weak",
            "Unverified memory item", 0.1, "test");

        nexcomp::AutonomousPlanningOptions options;
        options.objective = "Improve compiler optimization research";
        const auto plan = nexcomp::AutonomousPlanningEngine(memory).plan(options);
        assert(!plan.tasks.empty());
        assert(plan.objective == options.objective);
        assert(plan.persisted);
        assert(plan.hypotheses == 1);
        assert(plan.experiment_runs == 1);
        assert(plan.research_insights == 1);
        assert(plan.low_confidence_records == 1);
        assert(memory.find_by_key(plan.plan_key).has_value());

        for (std::size_t i = 0; i < plan.tasks.size(); ++i) {
            assert(plan.tasks[i].id == i + 1);
            for (const auto dependency : plan.tasks[i].dependencies)
                assert(dependency > 0 && dependency < plan.tasks[i].id);
            assert(plan.tasks[i].priority >= 0.0 && plan.tasks[i].priority <= 1.0);
            assert(memory.find_by_key(plan.plan_key + "/task/" +
                std::to_string(plan.tasks[i].id)).has_value());
        }

        const auto revised = nexcomp::AutonomousPlanningEngine(memory).replan(plan.plan_key);
        assert(revised.previous_plan_key == plan.plan_key);
        assert(revised.objective == plan.objective);
        assert(revised.persisted);
        const auto links = memory.related(revised.plan_key);
        bool supersedes = false;
        for (const auto& link : links)
            if (link.relation == "supersedes" && link.to_key == plan.plan_key)
                supersedes = true;
        assert(supersedes);

        bool rejected = false;
        try {
            nexcomp::AutonomousPlanningOptions invalid;
            invalid.max_tasks = 0;
            (void)nexcomp::AutonomousPlanningEngine(memory).plan(invalid);
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            (void)nexcomp::AutonomousPlanningEngine(memory).replan("missing-plan");
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        nexcomp::AutonomousPlanningOptions bounded;
        bounded.max_tasks = 2;
        bounded.persist = false;
        const auto partial = nexcomp::AutonomousPlanningEngine(memory).plan(bounded);
        assert(partial.tasks.size() == 2);
        assert(partial.truncated);
        assert(!partial.persisted);
    }

    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
    return 0;
}
