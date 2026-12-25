#pragma once

#include "nexcomp/core/persistent_memory.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace nexcomp {

struct KnowledgeGraphOptions {
    std::size_t max_nodes{500};
    std::size_t max_edges{2000};
    std::size_t max_hotspots{20};
};

struct KnowledgeGraphNode {
    MemoryEntry memory;
    std::size_t incoming{};
    std::size_t outgoing{};
    std::size_t degree{};
    double centrality{};
};

struct KnowledgeGraphEdge {
    std::string from_key;
    std::string relation;
    std::string to_key;
};

struct KnowledgeGraphReport {
    std::vector<KnowledgeGraphNode> nodes;
    std::vector<KnowledgeGraphEdge> edges;
    std::vector<KnowledgeGraphNode> hotspots;
    std::vector<std::pair<std::string, std::size_t>> relation_counts;
    std::size_t connected_components{};
    std::size_t isolated_nodes{};
    std::size_t cyclic_components{};
    std::size_t nodes_examined{};
    std::size_t edges_examined{};
    bool truncated{};
    std::vector<std::string> diagnostics;
};

class KnowledgeGraphAnalyzer {
public:
    [[nodiscard]] KnowledgeGraphReport analyze(
        const PersistentMemory& memory,
        const KnowledgeGraphOptions& options = {}) const;
};

} // namespace nexcomp
