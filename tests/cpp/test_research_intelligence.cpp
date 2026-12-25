#include "nexcomp/research/research_intelligence.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <stdexcept>

int main() {
    const std::string path = "nexcomp_research_intelligence_test.db";
    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());

    {
        nexcomp::PersistentMemory memory(path);
        memory.remember("research_hypothesis", "hypothesis/a",
            "Statement: compiler cache improves build speed\nStatus: supported");
        memory.remember("research_hypothesis", "hypothesis/b",
            "Statement: parallel compilation reduces latency\nStatus: inconclusive");
        memory.remember("research_hypothesis", "hypothesis/c",
            "Statement: cache has no effect\nStatus: refuted");
        memory.remember("hypothesis_evidence", "hypothesis/a/evidence/1",
            "Polarity: supports\nStatement: compiler cache improves build speed\nConfidence: 0.9");
        memory.remember("hypothesis_evidence", "hypothesis/b/evidence/1",
            "Polarity: supports\nStatement: parallel compilation reduces build speed\nConfidence: 0.6");
        memory.remember("hypothesis_evidence", "hypothesis/b/evidence/2",
            "Polarity: refutes\nStatement: parallel compilation does not reduce build speed\nConfidence: 0.5");
        memory.remember("hypothesis_evidence", "hypothesis/c/evidence/1",
            "Polarity: refutes\nStatement: compiler cache has no effect on build speed\nConfidence: 0.9");

        const auto report = nexcomp::research::ResearchIntelligence(memory).analyze(
            "compiler performance");
        assert(report.hypotheses_examined == 3);
        assert(report.supported_hypotheses == 1);
        assert(report.inconclusive_hypotheses == 1);
        assert(report.refuted_hypotheses == 1);
        assert(report.evidence_examined == 4);
        assert(report.supporting_evidence == 2);
        assert(report.refuting_evidence == 2);
        assert(report.conflicting_hypotheses == 1);
        assert(!report.recurring_patterns.empty());
        assert(report.persisted);
        assert(memory.find_by_key(report.insight_key).has_value());
        assert(!memory.related(report.insight_key).empty());

        nexcomp::research::ResearchIntelligenceOptions no_persist;
        no_persist.persist = false;
        const auto second = nexcomp::research::ResearchIntelligence(memory).analyze(
            "compiler performance", no_persist);
        assert(!second.persisted);
        assert(second.evidence_examined == report.evidence_examined);

        bool rejected = false;
        try {
            (void)nexcomp::research::ResearchIntelligence(memory).analyze("");
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            auto invalid = no_persist;
            invalid.max_memories = 0;
            (void)nexcomp::research::ResearchIntelligence(memory).analyze(
                "compiler performance", invalid);
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }

    std::remove(path.c_str());
    std::remove((path + "-wal").c_str());
    std::remove((path + "-shm").c_str());
    return 0;
}
