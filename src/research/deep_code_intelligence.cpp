#include "nexcomp/research/deep_code_intelligence.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace nexcomp::research {

DeepCodeIntelligenceReport DeepCodeIntelligence::analyze(
    const CodeAnalysisReport& code,
    const DeepCodeIntelligenceOptions& options) const {
    DeepCodeIntelligenceReport report;
    const auto limit = std::min<std::size_t>(options.max_issues, 20000);
    auto add = [&](CodeIssueSeverity severity, std::string rule, std::string message,
                   std::string file, std::string symbol, std::size_t line) {
        if (report.issues.size() >= limit) {
            report.truncated = true;
            return;
        }
        report.issues.push_back({severity, std::move(rule), std::move(message),
                                 std::move(file), std::move(symbol), line});
        if (severity == CodeIssueSeverity::Error) ++report.errors;
        else if (severity == CodeIssueSeverity::Warning) ++report.warnings;
        else ++report.info;
    };

    using Key = std::pair<std::string, std::string>;
    std::map<Key, std::vector<const CodeSymbol*>> definitions;
    std::map<Key, std::vector<const CodeSymbol*>> declarations;
    std::set<std::string> known_names;
    for (const auto& symbol : code.symbols) {
        known_names.insert(symbol.name);
        auto& bucket = symbol.definition ? definitions[Key{symbol.kind, symbol.name}]
                                         : declarations[Key{symbol.kind, symbol.name}];
        bucket.push_back(&symbol);
    }

    if (options.report_unresolved_calls) {
        for (const auto& call : code.calls) {
            if (known_names.contains(call.callee)) continue;
            add(CodeIssueSeverity::Warning, "CODE001",
                "Call target has no matching symbol in the analyzed source set.",
                call.file, call.callee, call.line);
        }
    }

    if (options.report_ambiguous_calls) {
        for (const auto& call : code.calls) {
            std::set<std::string> candidate_files;
            for (const auto& [key, symbols] : definitions) {
                if (key.second != call.callee) continue;
                for (const auto* symbol : symbols) candidate_files.insert(symbol->file);
            }
            if (candidate_files.size() > 1) {
                add(CodeIssueSeverity::Warning, "CODE002",
                    "Call target has definitions in multiple files; overload and namespace resolution is unavailable.",
                    call.file, call.callee, call.line);
            }
        }
    }

    if (options.report_unimplemented_declarations) {
        for (const auto& [key, symbols] : declarations) {
            const auto found = definitions.find(key);
            if (found != definitions.end() && !found->second.empty()) continue;
            for (const auto* symbol : symbols) {
                add(CodeIssueSeverity::Warning, "CODE003",
                    "Declaration has no matching definition in the analyzed source set.",
                    symbol->file, symbol->name, symbol->line);
            }
        }
    }

    if (options.report_conflicting_declarations) {
        for (const auto& [key, symbols] : declarations) {
            std::set<std::string> signatures;
            for (const auto* symbol : symbols)
                if (!symbol->signature.empty()) signatures.insert(symbol->signature);
            if (signatures.size() > 1) {
                const auto* first = symbols.front();
                add(CodeIssueSeverity::Warning, "CODE004",
                    "Declarations with the same kind and name have different lexical signatures.",
                    first->file, key.second, first->line);
            }
        }
    }

    std::sort(report.issues.begin(), report.issues.end(),
        [](const CodeIssue& a, const CodeIssue& b) {
            return std::tie(a.rule, a.file, a.line, a.symbol) <
                   std::tie(b.rule, b.file, b.line, b.symbol);
        });
    return report;
}

} // namespace nexcomp::research
