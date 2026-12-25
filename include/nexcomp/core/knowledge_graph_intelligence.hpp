#pragma once

#include "nexcomp/core/knowledge_graph.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp {

struct KnowledgePathReport {
    std::string from_key;
    std::string to_key;
    std::vector<MemoryEntry> path;
    bool found{};
    bool truncated{};
    std::vector<std::string> diagnostics;
};

struct KnowledgeCommunity {
    std::vector<MemoryEntry> members;
    std::size_t internal_edges{};
};

struct KnowledgeCommunitiesReport {
    std::vector<KnowledgeCommunity> communities;
    std::size_t nodes_examined{};
    std::size_t edges_examined{};
    bool truncated{};
    std::vector<std::string> diagnostics;
};

class KnowledgeGraphIntelligence {
public:
    [[nodiscard]] KnowledgePathReport shortest_path(
        const PersistentMemory& memory, const std::string& from_key,
        const std::string& to_key, const KnowledgeGraphOptions& options = {}) const;

    [[nodiscard]] KnowledgeCommunitiesReport communities(
        const PersistentMemory& memory, const KnowledgeGraphOptions& options = {}) const;
};

} // namespace nexcomp
