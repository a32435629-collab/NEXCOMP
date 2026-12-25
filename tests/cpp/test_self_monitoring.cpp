#include "nexcomp/core/self_monitoring.hpp"

#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <string>

int main() {
    const std::string path = "nexcomp_self_monitoring_test.db";
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());

    {
        nexcomp::PersistentMemory memory(path);
        memory.remember("research_hypothesis", "hypothesis/one",
            "Status: supported", 0.9, "test");
        memory.remember("experiment_run", "experiment/one",
            "Status: completed", 0.2, "test");
        memory.remember("research_insight", "insight/one",
            "Summary: evidence reviewed", 0.8, "test");
        (void)memory.relate("hypothesis/one", "tested_by", "experiment/one");

        nexcomp::SelfMonitoringOptions options;
        options.persist_report = false;
        const auto report = nexcomp::SelfMonitoringEngine(memory).inspect(options);
        assert(report.records_examined == 3);
        assert(report.links_examined == 1);
        assert(report.records_by_kind == 3);
        assert(report.low_confidence_records == 1);
        assert(report.empty_records == 0);
        assert(report.orphan_links == 0);
        assert(report.hypotheses == 1);
        assert(report.experiment_runs == 1);
        assert(report.research_insights == 1);
        assert(!report.findings.empty());
        assert(!report.recommendations.empty());
        assert(!report.persisted);

        auto bounded = options;
        bounded.max_records = 1;
        const auto partial = nexcomp::SelfMonitoringEngine(memory).inspect(bounded);
        assert(partial.truncated);
        assert(partial.orphan_links == 1);

        options.persist_report = true;
        const auto persisted = nexcomp::SelfMonitoringEngine(memory).inspect(options);
        assert(persisted.persisted);
        assert(memory.find_by_key(persisted.report_key).has_value());

        bool rejected = false;
        try {
            auto invalid = options;
            invalid.low_confidence_threshold = 1.5;
            (void)nexcomp::SelfMonitoringEngine(memory).inspect(invalid);
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            auto invalid = options;
            invalid.max_records = 0;
            (void)nexcomp::SelfMonitoringEngine(memory).inspect(invalid);
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }

    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
    return 0;
}
