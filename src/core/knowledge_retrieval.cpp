#include "nexcomp/core/knowledge_retrieval.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace nexcomp {
namespace {

std::vector<std::string> tokenize(const std::string& text) {
    std::vector<std::string> result;
    std::unordered_set<std::string> seen;
    std::string word;
    auto flush = [&] {
        if (word.size() > 1 && seen.insert(word).second) result.push_back(word);
        word.clear();
    };
    for (unsigned char ch : text) {
        if (std::isalnum(ch) || ch >= 0x80) word.push_back(
            static_cast<char>(ch < 0x80 ? std::tolower(ch) : ch));
        else flush();
    }
    flush();
    if (result.size() > 32) result.resize(32);
    return result;
}

std::string fts_query(const std::vector<std::string>& terms) {
    std::string result;
    for (const auto& term : terms) {
        if (!result.empty()) result += " OR ";
        result += '"';
        for (char ch : term) {
            if (ch == '"' || ch == '*' || ch == ':' || ch == '^') continue;
            result += ch;
        }
        result += '"';
    }
    return result;
}

double score_entry(const MemoryEntry& entry, const std::vector<std::string>& terms,
                   const std::string& query, const KnowledgeRetrievalOptions& options) {
    const auto content_terms = tokenize(entry.content);
    const auto key_terms = tokenize(entry.key);
    const auto kind_terms = tokenize(entry.kind);
    const auto source_terms = tokenize(entry.source);
    std::unordered_set<std::string> content(content_terms.begin(), content_terms.end());
    std::unordered_set<std::string> key(key_terms.begin(), key_terms.end());
    std::unordered_set<std::string> kind(kind_terms.begin(), kind_terms.end());
    std::unordered_set<std::string> source(source_terms.begin(), source_terms.end());

    double weighted = 0.0, total = 0.0;
    for (const auto& term : terms) {
        const double weight = 1.0;
        total += weight;
        if (content.contains(term)) weighted += 1.0;
        else if (key.contains(term)) weighted += 0.85;
        else if (kind.contains(term)) weighted += 0.55;
        else if (source.contains(term)) weighted += 0.15;
    }
    if (total == 0.0) return 0.0;
    double score = weighted / total;
    score *= 1.0 - options.confidence_weight +
             options.confidence_weight * std::clamp(entry.confidence, 0.0, 1.0);
    if (!query.empty() && entry.content.find(query) != std::string::npos)
        score = std::min(1.0, score + options.phrase_bonus);
    return std::clamp(score, 0.0, 1.0);
}

} // namespace

KnowledgeContext KnowledgeRetriever::retrieve(
    const PersistentMemory& memory, const std::string& query,
    const KnowledgeRetrievalOptions& options,
    const std::vector<std::string>& prior_context_keys) const {
    KnowledgeContext result;
    result.query = query;
    const auto terms = tokenize(query);
    if (terms.empty()) {
        result.diagnostics.push_back("Query contains no searchable terms.");
        return result;
    }
    if (options.max_results == 0 || options.max_context_bytes == 0) {
        result.diagnostics.push_back("Result or context limit is zero.");
        return result;
    }

    const auto candidate_query = fts_query(terms);
    std::unordered_map<std::string, RetrievedMemory> ranked;
    try {
        const auto candidates = memory.recall(candidate_query,
            std::min<std::size_t>(options.max_candidates, 500));
        result.candidates_examined = candidates.size();
        for (const auto& entry : candidates) {
            const double score = score_entry(entry, terms, query, options);
            if (score >= options.minimum_score)
                ranked.emplace(entry.kind + "\n" + entry.key,
                    RetrievedMemory{entry, score, false, {}, {}});
        }
    } catch (const std::exception& error) {
        result.diagnostics.push_back(std::string("Full-text candidate search failed: ") + error.what());
    }

    std::size_t expanded = 0;
    std::unordered_set<std::string> visited;
    for (const auto& item : ranked) visited.insert(item.first);
    std::vector<std::pair<std::string, std::string>> expansion_seeds;
    for (const auto& item : ranked) expansion_seeds.emplace_back(item.second.entry.key, item.second.entry.key);
    for (const auto& key : prior_context_keys) {
        if (!key.empty()) expansion_seeds.emplace_back(key, "prior-context");
    }

    for (const auto& [key, origin] : expansion_seeds) {
        if (expanded >= options.max_related) break;
        for (const auto& link : memory.related(key)) {
            const bool forward = link.from_key == key;
            const std::string neighbor = forward ? link.to_key : link.from_key;
            const auto identity = std::string("memory\n") + neighbor;
            if (visited.contains(identity)) continue;
            const auto linked = memory.find_by_key(neighbor);
            if (!linked) continue;
            visited.insert(identity);
            ++expanded;
            const double lexical = score_entry(*linked, terms, query, options);
            const double score = std::max(0.0, lexical * 0.65 + 0.10);
            if (score >= options.minimum_score) {
                ranked.emplace(linked->kind + "\n" + linked->key,
                    RetrievedMemory{*linked, score, true, origin, link.relation});
            }
            if (expanded >= options.max_related) break;
        }
    }

    for (auto& [key, item] : ranked) result.memories.push_back(std::move(item));
    std::stable_sort(result.memories.begin(), result.memories.end(),
        [](const RetrievedMemory& a, const RetrievedMemory& b) {
            if (a.relevance != b.relevance) return a.relevance > b.relevance;
            if (a.entry.confidence != b.entry.confidence)
                return a.entry.confidence > b.entry.confidence;
            return a.entry.key < b.entry.key;
        });

    std::size_t bytes = 0;
    std::vector<RetrievedMemory> bounded;
    for (auto& item : result.memories) {
        const std::size_t item_bytes = item.entry.kind.size() + item.entry.key.size() +
            item.entry.content.size() + item.entry.source.size() + item.linked_from.size() +
            item.relation.size() + 64;
        if (bounded.size() >= options.max_results ||
            item_bytes > options.max_context_bytes - std::min(bytes, options.max_context_bytes)) {
            result.truncated = true;
            continue;
        }
        bytes += item_bytes;
        bounded.push_back(std::move(item));
    }
    result.memories = std::move(bounded);
    result.context_bytes = bytes;
    if (result.memories.empty())
        result.diagnostics.push_back("No stored memories met the retrieval threshold.");
    return result;
}

} // namespace nexcomp
