#include "nexcomp/research/architecture_analysis.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>
#include <unordered_map>
#include <unordered_set>

namespace nexcomp::research {
namespace {

std::string layer_for(const std::string& path, const std::string& kind) {
    const auto slash = path.find('/');
    const auto root = path.substr(0, slash);
    if (root == "src" || root == "source" || root == "lib") return "implementation";
    if (root == "include" || root == "headers") return "public-api";
    if (root == "tests" || root == "test") return "tests";
    if (root == "docs" || root == "doc") return "documentation";
    if (root == ".github" || root == "scripts" || root == "tools") return "tooling";
    if (kind == "manifest") return "build-system";
    return "other";
}

} // namespace

ArchitectureAnalysisReport ArchitectureAnalyzer::analyze(
    const std::vector<ArchitectureFile>& files,
    const std::vector<ArchitectureInclude>& includes,
    const CodeAnalysisReport& code) const {
    ArchitectureAnalysisReport report;
    constexpr std::size_t max_nodes = 4096;
    constexpr std::size_t max_edges = 16384;

    std::unordered_map<std::string, std::size_t> index;
    index.reserve(std::min(files.size(), max_nodes));
    for (const auto& file : files) {
        if (report.nodes.size() >= max_nodes) {
            report.diagnostics.emplace_back("Architecture node limit reached; graph is partial.");
            break;
        }
        if (file.path.empty() || index.contains(file.path)) continue;
        const auto id = report.nodes.size();
        index.emplace(file.path, id);
        report.nodes.push_back({file.path, layer_for(file.path, file.kind), 0, 0, 0.0,
                                file.entry_point});
    }

    std::set<std::string> layers;
    for (const auto& node : report.nodes) layers.insert(node.layer);
    report.layers.assign(layers.begin(), layers.end());

    std::set<std::tuple<std::string, std::string, std::string>> unique_edges;
    auto add_edge = [&](const std::string& from, const std::string& to,
                        const std::string& kind, std::size_t line) {
        if (report.edges.size() >= max_edges) return;
        if (!index.contains(from) || !index.contains(to)) return;
        if (from == to && kind != "include") {
            // Self-calls are meaningful graph edges and can expose recursion.
        }
        if (!unique_edges.emplace(from, to, kind).second) return;
        report.edges.push_back({from, to, kind, line});
        auto& source = report.nodes[index.at(from)];
        auto& target = report.nodes[index.at(to)];
        ++source.outgoing;
        ++target.incoming;
    };

    for (const auto& include : includes) {
        if (include.to.empty() || !index.contains(include.to)) {
            ++report.unresolved_include_edges;
            continue;
        }
        add_edge(include.from, include.to, "include", 0);
    }

    std::unordered_map<std::string, std::vector<std::string>> definitions;
    for (const auto& symbol : code.symbols) {
        if (symbol.definition)
            definitions[symbol.name].push_back(symbol.file);
    }
    for (const auto& call : code.calls) {
        const auto found = definitions.find(call.callee);
        if (found == definitions.end()) {
            ++report.unresolved_symbol_edges;
            continue;
        }
        bool linked = false;
        for (const auto& target : found->second) {
            if (target == call.file) continue;
            add_edge(call.file, target, "call", call.line);
            linked = true;
        }
        if (!linked && !index.contains(call.file)) ++report.unresolved_symbol_edges;
    }
    for (const auto& ref : code.type_references) {
        const auto found = definitions.find(ref.type_name);
        if (found == definitions.end()) continue;
        for (const auto& target : found->second)
            if (target != ref.file) add_edge(ref.file, target, "type", ref.line);
    }

    const auto n = report.nodes.size();
    std::vector<std::vector<std::size_t>> adjacency(n);
    for (const auto& edge : report.edges)
        adjacency[index.at(edge.from)].push_back(index.at(edge.to));

    // Tarjan strongly-connected components: a component with >1 node is a cycle.
    std::vector<int> discovery(n, -1), low(n, -1);
    std::vector<std::size_t> stack;
    std::vector<bool> on_stack(n, false);
    int clock = 0;
    std::function<void(std::size_t)> visit = [&](std::size_t v) {
        discovery[v] = low[v] = clock++;
        stack.push_back(v);
        on_stack[v] = true;
        for (const auto w : adjacency[v]) {
            if (discovery[w] == -1) {
                visit(w);
                low[v] = std::min(low[v], low[w]);
            } else if (on_stack[w]) {
                low[v] = std::min(low[v], discovery[w]);
            }
        }
        if (low[v] != discovery[v]) return;
        ArchitectureCycle component;
        while (!stack.empty()) {
            const auto w = stack.back();
            stack.pop_back();
            on_stack[w] = false;
            component.files.push_back(report.nodes[w].path);
            if (w == v) break;
        }
        if (component.files.size() > 1 ||
            std::find(adjacency[v].begin(), adjacency[v].end(), v) != adjacency[v].end()) {
            std::sort(component.files.begin(), component.files.end());
            report.cycles.push_back(std::move(component));
        }
    };
    for (std::size_t i = 0; i < n; ++i)
        if (discovery[i] == -1) visit(i);

    for (auto& node : report.nodes) {
        const auto degree = node.incoming + node.outgoing;
        node.centrality = n > 1
            ? static_cast<double>(degree) / static_cast<double>(2 * (n - 1))
            : 0.0;
        if (degree >= 2) {
            report.hotspots.push_back({node.path, degree,
                node.incoming > 0 && node.outgoing > 0
                    ? "high coupling: incoming and outgoing dependencies"
                    : (node.incoming > 0 ? "widely depended upon" : "depends on many files")});
        }
    }
    std::sort(report.hotspots.begin(), report.hotspots.end(),
        [](const auto& a, const auto& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.path < b.path;
        });
    if (report.hotspots.size() > 20) report.hotspots.resize(20);
    if (report.edges.size() >= max_edges)
        report.diagnostics.emplace_back("Architecture edge limit reached; graph is partial.");
    return report;
}

} // namespace nexcomp::research
