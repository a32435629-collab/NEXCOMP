#pragma once

#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/core/persistent_memory.hpp"
#include "nexcomp/research/source_discovery.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class ResearchAction {
    DefineScope,
    RecallMemory,
    InspectIndexedKnowledge,
    IdentifyGaps,
    DiscoverSources,
    AcquireSources,
    ExtractClaims,
    ValidateEvidence,
    DesignExperiments,
    ConsolidateFindings,
    Reassess
};

struct ResearchPlanOptions {
    std::size_t max_steps{16};
    std::size_t max_sources{8};
    std::size_t max_memory_items{12};
    bool include_github{true};
    bool persist_plan{true};
};

struct ResearchPlanStep {
    std::size_t id{};
    ResearchAction action{ResearchAction::DefineScope};
    std::string title;
    std::string rationale;
    std::string query;
    double priority{};
    std::vector<std::size_t> dependencies;
    bool requires_external_access{false};
};

struct ResearchPlan {
    std::string objective;
    std::string plan_key;
    std::size_t memory_matches{};
    std::size_t indexed_documents{};
    std::vector<MemoryEntry> relevant_memories;
    std::vector<Document> relevant_documents;
    std::vector<SourceCandidate> candidate_sources;
    std::vector<std::string> knowledge_gaps;
    std::vector<ResearchPlanStep> steps;
    std::vector<std::string> diagnostics;
    bool persisted{false};
    bool truncated{false};
};

// Builds bounded, provenance-aware research plans. Planning does not fetch
// candidate pages, execute code, assert that sources are true, or run experiments.
class AutonomousResearchPlanner {
public:
    explicit AutonomousResearchPlanner(
        const KnowledgeBase& knowledge,
        PersistentMemory& memory,
        SourceDiscoveryEngine::Fetch fetch = {});

    [[nodiscard]] ResearchPlan plan(
        const std::string& objective,
        const ResearchPlanOptions& options = {}) const;

private:
    const KnowledgeBase& knowledge_;
    PersistentMemory& memory_;
    SourceDiscoveryEngine source_discovery_;
};

[[nodiscard]] const char* to_string(ResearchAction action) noexcept;

} // namespace nexcomp::research
