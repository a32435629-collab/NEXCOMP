#include "nexcomp/core/knowledge_graph_intelligence.hpp"

#include <algorithm>
#include <queue>
#include <unordered_map>
#include <unordered_set>

namespace nexcomp {
namespace {
struct IndexedGraph {
    KnowledgeGraphReport report;
    std::unordered_map<std::string, std::size_t> index;
    std::vector<std::vector<std::size_t>> adjacency;
};

IndexedGraph build_graph(const PersistentMemory& memory, const KnowledgeGraphOptions& options) {
    IndexedGraph graph;
    graph.report = KnowledgeGraphAnalyzer{}.analyze(memory, options);
    graph.adjacency.resize(graph.report.nodes.size());
    std::unordered_set<std::string> duplicates;
    for (std::size_t i = 0; i < graph.report.nodes.size(); ++i) {
        const auto& key = graph.report.nodes[i].memory.key;
        if (!graph.index.emplace(key, i).second) duplicates.insert(key);
    }
    for (const auto& key : duplicates) graph.index.erase(key);
    for (const auto& edge : graph.report.edges) {
        const auto from = graph.index.find(edge.from_key);
        const auto to = graph.index.find(edge.to_key);
        if (from == graph.index.end() || to == graph.index.end()) continue;
        graph.adjacency[from->second].push_back(to->second);
        graph.adjacency[to->second].push_back(from->second);
    }
    return graph;
}
}

KnowledgePathReport KnowledgeGraphIntelligence::shortest_path(
    const PersistentMemory& memory, const std::string& from_key,
    const std::string& to_key, const KnowledgeGraphOptions& options) const {
    KnowledgePathReport result;
    result.from_key = from_key;
    result.to_key = to_key;
    const auto graph = build_graph(memory, options);
    result.truncated = graph.report.truncated;
    result.diagnostics = graph.report.diagnostics;
    const auto from = graph.index.find(from_key);
    const auto to = graph.index.find(to_key);
    if (from == graph.index.end() || to == graph.index.end()) {
        result.diagnostics.push_back("A path endpoint is missing or ambiguous in the bounded graph.");
        return result;
    }

    const auto count = graph.report.nodes.size();
    const auto none = count;
    std::vector<std::size_t> parent(count, none);
    std::queue<std::size_t> pending;
    parent[from->second] = from->second;
    pending.push(from->second);
    while (!pending.empty() && parent[to->second] == none) {
        const auto current = pending.front();
        pending.pop();
        for (const auto next : graph.adjacency[current]) {
            if (parent[next] != none) continue;
            parent[next] = current;
            pending.push(next);
            if (next == to->second) break;
        }
    }
    if (parent[to->second] == none) return result;

    std::vector<std::size_t> reversed;
    for (auto current = to->second;; current = parent[current]) {
        reversed.push_back(current);
        if (current == from->second) break;
    }
    for (auto it = reversed.rbegin(); it != reversed.rend(); ++it)
        result.path.push_back(graph.report.nodes[*it].memory);
    result.found = true;
    return result;
}

KnowledgeCommunitiesReport KnowledgeGraphIntelligence::communities(
    const PersistentMemory& memory, const KnowledgeGraphOptions& options) const {
    KnowledgeCommunitiesReport result;
    const auto graph = build_graph(memory, options);
    result.nodes_examined = graph.report.nodes_examined;
    result.edges_examined = graph.report.edges_examined;
    result.truncated = graph.report.truncated;
    result.diagnostics = graph.report.diagnostics;

    std::vector<bool> visited(graph.report.nodes.size(), false);
    for (std::size_t start = 0; start < visited.size(); ++start) {
        if (visited[start]) continue;
        KnowledgeCommunity community;
        std::vector<std::size_t> stack{start};
        visited[start] = true;
        std::unordered_set<std::size_t> members;
        while (!stack.empty()) {
            const auto current = stack.back();
            stack.pop_back();
            members.insert(current);
            community.members.push_back(graph.report.nodes[current].memory);
            for (const auto next : graph.adjacency[current]) {
                if (!visited[next]) {
                    visited[next] = true;
                    stack.push_back(next);
                }
            }
        }
        for (const auto node : members)
            for (const auto next : graph.adjacency[node])
                if (members.contains(next) && node < next) ++community.internal_edges;
        std::sort(community.members.begin(), community.members.end(),
            [](const auto& a, const auto& b) { return a.key < b.key; });
        result.communities.push_back(std::move(community));
    }
    std::stable_sort(result.communities.begin(), result.communities.end(),
        [](const auto& a, const auto& b) {
            if (a.members.size() != b.members.size()) return a.members.size() > b.members.size();
            return a.members.front().key < b.members.front().key;
        });
    return result;
}

} // namespace nexcomp
