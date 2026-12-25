#pragma once

#include "nexcomp/core/persistent_memory.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp {

struct KnowledgeRetrievalOptions {
    std::size_t max_candidates{80};
    std::size_t max_results{12};
    std::size_t max_related{16};
    std::size_t max_context_bytes{24 * 1024};
    double minimum_score{0.08};
    double confidence_weight{0.20};
    double phrase_bonus{0.15};
};

struct RetrievedMemory {
    MemoryEntry entry;
    double relevance{};
    bool expanded_from_link{};
    std::string linked_from;
    std::string relation;
};

struct KnowledgeContext {
    std::string query;
    std::vector<RetrievedMemory> memories;
    std::size_t candidates_examined{};
    std::size_t context_bytes{};
    bool truncated{};
    std::vector<std::string> diagnostics;
};

// Deterministic lexical retrieval with confidence weighting and bounded graph expansion.
// Scores are ranking heuristics, not probabilities or semantic-equivalence claims.
class KnowledgeRetriever {
public:
    [[nodiscard]] KnowledgeContext retrieve(
        const PersistentMemory& memory, const std::string& query,
        const KnowledgeRetrievalOptions& options = {},
        const std::vector<std::string>& prior_context_keys = {}) const;
};

} // namespace nexcomp
