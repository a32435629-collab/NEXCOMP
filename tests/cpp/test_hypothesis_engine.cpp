#include "nexcomp/research/hypothesis_engine.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <stdexcept>

int main() {
    using namespace nexcomp;
    using namespace nexcomp::research;

    const auto path = std::filesystem::temp_directory_path() /
        "nexcomp_hypothesis_engine_test.db";
    std::error_code ignored;
    std::filesystem::remove(path, ignored);

    {
        PersistentMemory memory(path.string());
        HypothesisEngine engine(memory);
        ResearchPlan plan;
        plan.objective = "C++ compiler optimization";
        plan.plan_key = "research-plan/test";
        plan.candidate_sources.push_back({});
        plan.relevant_documents.push_back({});
        plan.knowledge_gaps = {
            "No experimental evidence has been evaluated.",
            "Independent corroboration is still required."
        };

        const auto hypotheses = engine.generate(plan);
        assert(hypotheses.size() == 4);
        assert(hypotheses.front().priority >= hypotheses.back().priority);
        for (const auto& item : hypotheses) {
            assert(!item.id.empty());
            assert(!item.statement.empty());
            assert(item.status == HypothesisStatus::Proposed);
        }

        auto candidate = hypotheses.front();
        engine.add_evidence(candidate, {
            EvidencePolarity::Supports,
            "A directly relevant claim was found in an official specification.",
            "https://spec.example.test/compiler", 0.9
        });
        // One evidence item below the decisive-weight threshold is not
        // enough to support the hypothesis; its status is inconclusive.
        assert(candidate.status == HypothesisStatus::Inconclusive);
        engine.add_evidence(candidate, {
            EvidencePolarity::Supports,
            "An independent source corroborates the same claim.",
            "https://docs.example.test/compiler", 0.9
        });
        assert(candidate.status == HypothesisStatus::Supported);
        assert(candidate.evidence.size() == 2);
        assert(candidate.supporting_weight > 1.7);
        assert(memory.find_by_key(candidate.id).has_value());
        assert(memory.related(candidate.id).size() == 2);

        auto contradicted = hypotheses.back();
        engine.add_evidence(contradicted, {
            EvidencePolarity::Refutes, "The experiment did not reproduce the result.",
            "experiment://run/1", 0.8
        });
        engine.add_evidence(contradicted, {
            EvidencePolarity::Refutes, "A separate run also failed the acceptance criterion.",
            "experiment://run/2", 0.8
        });
        assert(contradicted.status == HypothesisStatus::Refuted);

        auto mixed = hypotheses[1];
        engine.add_evidence(mixed, {
            EvidencePolarity::Supports, "Partial support.", "https://a.example.test", 0.8
        });
        engine.add_evidence(mixed, {
            EvidencePolarity::Refutes, "Conflicting result.", "https://b.example.test", 0.8
        });
        assert(mixed.status == HypothesisStatus::Inconclusive);

        HypothesisOptions bounded;
        bounded.max_hypotheses = 2;
        bounded.persist = false;
        assert(engine.generate(plan, bounded).size() == 2);

        bool rejected = false;
        try {
            HypothesisOptions invalid;
            invalid.max_hypotheses = 0;
            (void)engine.generate(plan, invalid);
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            auto invalid = hypotheses.front();
            engine.add_evidence(invalid, {
                EvidencePolarity::Supports, "Missing source", "", 0.9
            });
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            auto invalid = hypotheses.front();
            engine.add_evidence(invalid, {
                EvidencePolarity::Supports, "Bad confidence", "https://source.test",
                std::nan("")
            });
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }

    std::filesystem::remove(path, ignored);
    std::filesystem::remove(path.string() + "-wal", ignored);
    std::filesystem::remove(path.string() + "-shm", ignored);
    return 0;
}
