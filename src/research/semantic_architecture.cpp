#include "nexcomp/research/semantic_architecture.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace nexcomp::research {
namespace {

const ArchitectureNode* find_node(const ArchitectureAnalysisReport& report,
                                  const std::string& path) {
    const auto it = std::find_if(report.nodes.begin(), report.nodes.end(),
        [&](const ArchitectureNode& node) { return node.path == path; });
    return it == report.nodes.end() ? nullptr : &*it;
}

} // namespace

SemanticArchitectureReport SemanticArchitectureAnalyzer::analyze(
    const ArchitectureAnalysisReport& architecture,
    const CodeAnalysisReport& code,
    const SemanticArchitectureOptions& options) const {
    SemanticArchitectureReport report;
    const auto limit = std::min<std::size_t>(options.max_findings, 10000);
    auto add = [&](SemanticSeverity severity, std::string rule, std::string message,
                   std::string file, std::string related, std::size_t line) {
        if (report.findings.size() >= limit) {
            report.truncated = true;
            return;
        }
        report.findings.push_back({severity, std::move(rule), std::move(message),
                                   std::move(file), std::move(related), line});
        if (severity == SemanticSeverity::Error) ++report.errors;
        else if (severity == SemanticSeverity::Warning) ++report.warnings;
        else ++report.info;
    };

    // Enforce dependency direction using the inferred layer of each endpoint.
    for (const auto& edge : architecture.edges) {
        const auto* from = find_node(architecture, edge.from);
        const auto* to = find_node(architecture, edge.to);
        if (!from || !to) continue;
        const auto forbidden = std::find(options.forbidden_layer_dependencies.begin(),
            options.forbidden_layer_dependencies.end(),
            std::pair<std::string, std::string>{from->layer, to->layer});
        if (forbidden != options.forbidden_layer_dependencies.end()) {
            add(SemanticSeverity::Error, "ARCH001",
                "Forbidden dependency from layer '" + from->layer +
                "' to '" + to->layer + "' (" + edge.kind + ").",
                edge.from, edge.to, edge.line);
        }
    }

    // A public header should not expose implementation-only dependencies.
    for (const auto& edge : architecture.edges) {
        if (edge.kind != "include" && edge.kind != "type") continue;
        const auto* from = find_node(architecture, edge.from);
        const auto* to = find_node(architecture, edge.to);
        if (from && to && from->layer == "public-api" && to->layer == "other") {
            add(SemanticSeverity::Warning, "API001",
                "Public API depends on a file classified outside the known architecture layers.",
                edge.from, edge.to, edge.line);
        }
    }

    using SymbolKey = std::pair<std::string, std::string>;
    std::map<SymbolKey, std::vector<const CodeSymbol*>> definitions;
    std::map<SymbolKey, std::vector<const CodeSymbol*>> declarations;
    for (const auto& symbol : code.symbols) {
        const SymbolKey key{symbol.kind, symbol.name};
        (symbol.definition ? definitions[key] : declarations[key]).push_back(&symbol);
    }

    if (options.detect_duplicate_definitions) {
        for (const auto& [key, symbols] : definitions) {
            for (std::size_t i = 1; i < symbols.size(); ++i) {
                if (symbols[i]->file == symbols[0]->file) continue;
                add(SemanticSeverity::Warning, "API002",
                    "Multiple definitions detected for symbol '" + key.second +
                    "'; overloads and namespace qualification are not fully resolved.",
                    symbols[i]->file, symbols[0]->file, symbols[i]->line);
            }
        }
    }

    if (options.detect_signature_mismatches) {
        for (const auto& [key, declared] : declarations) {
            const auto found = definitions.find(key);
            if (found == definitions.end()) continue;
            for (const auto* declaration : declared) {
                for (const auto* definition : found->second) {
                    if (declaration->signature.empty() || definition->signature.empty() ||
                        declaration->signature == definition->signature) continue;
                    add(SemanticSeverity::Warning, "API003",
                        "Declaration and definition signatures differ for symbol '" +
                        key.second + "'; lexical comparison may report false positives.",
                        declaration->file, definition->file, declaration->line);
                }
            }
        }
    }

    std::sort(report.findings.begin(), report.findings.end(),
        [](const SemanticFinding& a, const SemanticFinding& b) {
            return std::tie(a.severity, a.rule, a.primary_file, a.line, a.related_file) <
                   std::tie(b.severity, b.rule, b.primary_file, b.line, b.related_file);
        });
    return report;
}

} // namespace nexcomp::research
