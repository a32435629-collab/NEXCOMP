#include "nexcomp/core/knowledge_graph.hpp"

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <unordered_set>

namespace nexcomp {
namespace {
std::string identity(const MemoryEntry& entry) { return entry.kind + "\n" + entry.key; }
}

KnowledgeGraphReport KnowledgeGraphAnalyzer::analyze(
    const PersistentMemory& memory, const KnowledgeGraphOptions& options) const {
    KnowledgeGraphReport report;
    if (options.max_nodes == 0 || options.max_edges == 0) {
        report.diagnostics.push_back("Node or edge limit is zero.");
        return report;
    }
    const auto node_limit = std::min<std::size_t>(options.max_nodes, 500);
    const auto entries = memory.list(node_limit + 1);
    report.truncated = entries.size() > node_limit;
    const auto count = std::min(entries.size(), node_limit);
    report.nodes_examined = count;
    report.nodes.reserve(count);

    std::unordered_map<std::string, std::size_t> unique_key;
    std::unordered_set<std::string> duplicate_keys;
    for (std::size_t i = 0; i < count; ++i) {
        report.nodes.push_back({entries[i]});
        if (!unique_key.emplace(entries[i].key, i).second) duplicate_keys.insert(entries[i].key);
    }
    for (const auto& key : duplicate_keys) unique_key.erase(key);

    const auto edge_limit = std::min<std::size_t>(options.max_edges, 20000);
    const auto links = memory.all_links(edge_limit + 1);
    if (links.size() > edge_limit) report.truncated = true;
    std::vector<std::vector<std::size_t>> directed(count), undirected(count);
    std::unordered_map<std::string, std::size_t> relation_counts;
    for (const auto& link : links) {
        if (report.edges.size() >= edge_limit) break;
        const auto from = unique_key.find(link.from_key);
        const auto to = unique_key.find(link.to_key);
        if (from == unique_key.end() || to == unique_key.end()) continue;
        const auto a = from->second, b = to->second;
        directed[a].push_back(b);
        undirected[a].push_back(b);
        undirected[b].push_back(a);
        ++report.nodes[a].outgoing;
        ++report.nodes[b].incoming;
        ++relation_counts[link.relation];
        report.edges.push_back({link.from_key, link.relation, link.to_key});
    }
    report.edges_examined = report.edges.size();
    for (std::size_t i = 0; i < count; ++i) {
        auto& node = report.nodes[i];
        node.degree = node.incoming + node.outgoing;
        node.centrality = count > 1 ? static_cast<double>(node.degree) /
            (2.0 * static_cast<double>(count - 1)) : 0.0;
        if (node.degree == 0) ++report.isolated_nodes;
    }
    for (const auto& item : relation_counts) report.relation_counts.push_back(item);
    std::sort(report.relation_counts.begin(), report.relation_counts.end(),
        [](const auto& a, const auto& b) {
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });

    std::vector<bool> visited(count, false);
    for (std::size_t i = 0; i < count; ++i) {
        if (visited[i]) continue;
        ++report.connected_components;
        std::vector<std::size_t> stack{ i };
        visited[i] = true;
        while (!stack.empty()) {
            const auto current = stack.back();
            stack.pop_back();
            for (const auto next : undirected[current])
                if (!visited[next]) { visited[next] = true; stack.push_back(next); }
        }
    }

    std::vector<unsigned char> color(count, 0);
    std::size_t back_edges = 0;
    std::function<void(std::size_t)> visit = [&](std::size_t node) {
        color[node] = 1;
        for (const auto next : directed[node]) {
            if (color[next] == 1) ++back_edges;
            else if (color[next] == 0) visit(next);
        }
        color[node] = 2;
    };
    for (std::size_t i = 0; i < count; ++i) if (color[i] == 0) visit(i);
    report.cycle_back_edges = back_edges;

    report.hotspots = report.nodes;
    std::stable_sort(report.hotspots.begin(), report.hotspots.end(),
        [](const auto& a, const auto& b) {
            if (a.degree != b.degree) return a.degree > b.degree;
            if (a.centrality != b.centrality) return a.centrality > b.centrality;
            return a.memory.key < b.memory.key;
        });
    report.hotspots.resize(std::min(report.hotspots.size(), options.max_hotspots));
    if (report.truncated)
        report.diagnostics.push_back("Graph analysis reached a configured node or edge limit.");
    if (!duplicate_keys.empty())
        report.diagnostics.push_back("Ambiguous duplicate keys were excluded from edge resolution.");
    return report;
}

} // namespace nexcomp
