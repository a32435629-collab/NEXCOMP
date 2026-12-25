#include "nexcomp/research/research_intelligence.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace nexcomp::research {
namespace {

std::string field_value(const std::string& content, const std::string& field) {
    const std::string prefix = field + ": ";
    std::istringstream input(content);
    std::string line;
    while (std::getline(input, line)) {
        if (line.rfind(prefix, 0) == 0) return line.substr(prefix.size());
    }
    return {};
}

std::vector<std::string> tokens(const std::string& value) {
    static const std::unordered_set<std::string> stop{
        "about","after","again","also","among","and","are","because","been",
        "before","being","between","could","does","each","from","have","into",
        "just","more","most","only","other","over","same","should","some",
        "such","than","that","their","them","there","these","they","this",
        "those","through","under","using","very","what","when","where","which",
        "while","with","will","would","your","hypothesis","evidence","experiment",
        "criteria","statement","observation","confidence","polarity","supports",
        "refutes","neutral"
    };
    std::vector<std::string> result;
    std::string current;
    for (const unsigned char ch : value) {
        if (std::isalnum(ch) || ch >= 128) {
            current.push_back(static_cast<char>(std::tolower(ch)));
        } else if (!current.empty()) {
            if (current.size() >= 4 && !stop.contains(current))
                result.push_back(current);
            current.clear();
        }
    }
    if (current.size() >= 4 && !stop.contains(current)) result.push_back(current);
    return result;
}

std::uint64_t stable_hash(std::string_view value) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char ch : value) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

struct HypothesisSummary {
    std::string status;
    std::size_t supporting{};
    std::size_t refuting{};
};

std::string serialize(const ResearchInsightReport& report) {
    std::ostringstream out;
    out << "Objective: " << report.objective << "\n"
        << "Hypotheses examined: " << report.hypotheses_examined << "\n"
        << "Supported: " << report.supported_hypotheses << "\n"
        << "Refuted: " << report.refuted_hypotheses << "\n"
        << "Inconclusive: " << report.inconclusive_hypotheses << "\n"
        << "Proposed: " << report.proposed_hypotheses << "\n"
        << "Evidence examined: " << report.evidence_examined << "\n"
        << "Supporting evidence: " << report.supporting_evidence << "\n"
        << "Refuting evidence: " << report.refuting_evidence << "\n"
        << "Neutral evidence: " << report.neutral_evidence << "\n"
        << "Conflicting hypotheses: " << report.conflicting_hypotheses << "\n"
        << "Recurring patterns:";
    for (const auto& pattern : report.recurring_patterns)
        out << "\n  " << pattern.term << " (" << pattern.evidence_count << " evidence records)";
    out << "\nRecommendations:";
    for (const auto& item : report.recommendations) out << "\n  - " << item;
    out << "\nLimitations: deterministic lexical synthesis; evidence is not authenticated.";
    return out.str();
}

} // namespace

ResearchInsightReport ResearchIntelligence::analyze(
    const std::string& objective, const ResearchIntelligenceOptions& options) const {
    if (objective.empty() || objective.size() > 4096)
        throw std::invalid_argument("Research objective must contain 1 to 4096 bytes");
    if (options.max_memories == 0 || options.max_memories > 5000 ||
        options.max_patterns == 0 || options.max_patterns > 64 ||
        options.min_pattern_frequency < 2 || options.min_pattern_frequency > 100)
        throw std::invalid_argument("Research intelligence limits are outside allowed bounds");

    ResearchInsightReport report;
    report.objective = objective;
    const auto memories = memory_.list(options.max_memories);
    report.memories_examined = memories.size();
    report.truncated = memories.size() == options.max_memories;

    std::map<std::string, HypothesisSummary> hypotheses;
    std::unordered_map<std::string, std::vector<std::string>> pattern_sources;
    std::unordered_set<std::string> seen_evidence;

    for (const auto& entry : memories) {
        if (entry.kind == "research_hypothesis") {
            auto& summary = hypotheses[entry.key];
            summary.status = field_value(entry.content, "Status");
        } else if (entry.kind == "hypothesis_evidence") {
            if (!seen_evidence.insert(entry.key).second) continue;
            ++report.evidence_examined;
            const auto polarity = field_value(entry.content, "Polarity");
            if (polarity == "supports") ++report.supporting_evidence;
            else if (polarity == "refutes") ++report.refuting_evidence;
            else ++report.neutral_evidence;

            const auto marker = entry.key.find("/evidence/");
            if (marker != std::string::npos) {
                auto& summary = hypotheses[entry.key.substr(0, marker)];
                if (polarity == "supports") ++summary.supporting;
                else if (polarity == "refutes") ++summary.refuting;
            }

            const auto statement = field_value(entry.content, "Statement");
            for (const auto& token : tokens(statement))
                pattern_sources[token].push_back(entry.key);
        }
    }

    report.hypotheses_examined = hypotheses.size();
    for (const auto& [key, item] : hypotheses) {
        (void)key;
        if (item.status == "supported") ++report.supported_hypotheses;
        else if (item.status == "refuted") ++report.refuted_hypotheses;
        else if (item.status == "inconclusive") ++report.inconclusive_hypotheses;
        else ++report.proposed_hypotheses;
        if (item.supporting != 0 && item.refuting != 0)
            ++report.conflicting_hypotheses;
    }

    std::vector<ResearchPattern> patterns;
    for (auto& [term, keys] : pattern_sources) {
        std::sort(keys.begin(), keys.end());
        keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        if (keys.size() < options.min_pattern_frequency) continue;
        patterns.push_back({term, keys.size(), std::move(keys)});
    }
    std::sort(patterns.begin(), patterns.end(),
        [](const ResearchPattern& a, const ResearchPattern& b) {
            if (a.evidence_count != b.evidence_count)
                return a.evidence_count > b.evidence_count;
            return a.term < b.term;
        });
    if (patterns.size() > options.max_patterns) patterns.resize(options.max_patterns);
    report.recurring_patterns = std::move(patterns);

    if (report.evidence_examined == 0)
        report.recommendations.push_back("Acquire traceable evidence and run a bounded experiment before drawing conclusions.");
    if (report.proposed_hypotheses != 0)
        report.recommendations.push_back("Design falsifiable tests for proposed hypotheses that have no decisive evidence.");
    if (report.inconclusive_hypotheses != 0 || report.conflicting_hypotheses != 0)
        report.recommendations.push_back("Resolve mixed evidence with independent sources or a discriminating experiment.");
    if (report.refuted_hypotheses != 0)
        report.recommendations.push_back("Update research plans that still rely on refuted hypotheses.");
    if (report.supported_hypotheses != 0)
        report.recommendations.push_back("Recheck supported conclusions against independent provenance before reuse.");
    if (!report.truncated)
        report.diagnostics.push_back("All records within the configured memory query limit were examined.");
    else
        report.diagnostics.push_back("Memory query reached its configured limit; synthesis may be incomplete.");
    report.diagnostics.push_back("Recurring terms indicate lexical co-occurrence, not causal or semantic relationships.");

    std::ostringstream key;
    key << "research-insight/" << std::hex << stable_hash(objective);
    report.insight_key = key.str();
    if (options.persist) {
        report.persisted = memory_.remember("research_insight", report.insight_key,
            serialize(report), 0.75, "research-intelligence:derived-from-persistent-evidence");
        for (const auto& [hypothesis_key, summary] : hypotheses) {
            (void)summary;
            (void)memory_.relate(report.insight_key, "synthesizes", hypothesis_key);
        }
    }
    return report;
}

} // namespace nexcomp::research
