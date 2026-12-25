#include "nexcomp/research/knowledge_extraction.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <string_view>
#include <unordered_map>

namespace nexcomp::research {
namespace {

struct Candidate {
    std::string text;
    std::string key;
    bool negated{};
    ClaimEvidence evidence;
};

std::string lower_ascii(std::string value) {
    for (char& c : value)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return value;
}

std::string normalize(std::string_view value) {
    std::string out;
    bool pending_space = false;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c >= 0x80) {
            if (pending_space && !out.empty()) out.push_back(' ');
            out.push_back(static_cast<char>(std::tolower(c)));
            pending_space = false;
        } else {
            pending_space = true;
        }
    }
    return out;
}

std::string host_of(const std::string& url) {
    const auto scheme = url.find("://");
    if (scheme == std::string::npos) return {};
    const auto start = scheme + 3;
    const auto end = url.find_first_of("/:?#", start);
    return lower_ascii(url.substr(start, end == std::string::npos ? end : end - start));
}

bool authoritative_host(const std::string& host) {
    return host == "learn.microsoft.com" || host == "microsoft.com" ||
           host.ends_with(".microsoft.com") || host.ends_with(".gov") ||
           host.ends_with(".edu");
}

bool candidate_sentence(const std::string& sentence) {
    if (sentence.size() < 35 || sentence.size() > 600) return false;
    const auto s = lower_ascii(sentence);
    static const std::regex indicators(
        R"((\bis\b|\bare\b|\bwas\b|\bwere\b|\bmeans\b|\bconsists of\b|\bcontains\b|\buses\b|\bsupports\b|\brequires\b|\bprovides\b|\bintroduced\b|\bdefined\b))",
        std::regex::icase);
    return std::regex_search(s, indicators);
}

std::vector<std::string> split_sentences(const std::string& body) {
    std::vector<std::string> out;
    std::string current;
    for (char c : body) {
        current.push_back(c);
        if ((c == '.' || c == '!' || c == '?') &&
            (current.size() < 2 || current[current.size() - 2] != '.')) {
            auto first = current.find_first_not_of(" \t\r\n");
            auto last = current.find_last_not_of(" \t\r\n");
            if (first != std::string::npos)
                out.push_back(current.substr(first, last - first + 1));
            current.clear();
        }
    }
    auto first = current.find_first_not_of(" \t\r\n");
    auto last = current.find_last_not_of(" \t\r\n");
    if (first != std::string::npos)
        out.push_back(current.substr(first, last - first + 1));
    return out;
}

void extract_code(const Document& doc, std::vector<CodeExample>& output) {
    const std::regex fence(R"(`{3,}[^\n]*\n([\s\S]*?)\n`{3,})");
    for (std::sregex_iterator it(doc.body.begin(), doc.body.end(), fence), end; it != end; ++it) {
        auto code = (*it)[1].str();
        if (code.size() >= 12 && code.size() <= 20000)
            output.push_back({std::move(code), {doc.id, doc.url, doc.title, doc.fetched_at}});
    }
}

} // namespace

KnowledgeExtractionEngine::KnowledgeExtractionEngine(const KnowledgeBase& knowledge) noexcept
    : knowledge_(knowledge) {}

KnowledgeExtractionReport KnowledgeExtractionEngine::run() const {
    KnowledgeExtractionReport report;
    std::vector<Candidate> candidates;
    const auto documents = knowledge_.list(10000);

    for (const auto& doc : documents) {
        const ClaimEvidence source{doc.id, doc.url, doc.title, doc.fetched_at};
        extract_code(doc, report.code_examples);
        for (auto sentence : split_sentences(doc.body)) {
            if (!candidate_sentence(sentence)) continue;
            const auto lowered = lower_ascii(sentence);
            const bool negated = lowered.find(" not ") != std::string::npos ||
                                 lowered.find("n't ") != std::string::npos;
            auto key = normalize(sentence);
            if (key.empty()) continue;
            if (negated) {
                auto pos = key.find(" not ");
                if (pos != std::string::npos) key.erase(pos, 4);
                else {
                    pos = key.find("n't ");
                    if (pos != std::string::npos) key.erase(pos, 4);
                }
            }
            candidates.push_back({std::move(sentence), std::move(key), negated, source});
        }
    }

    std::map<std::string, std::size_t> group_index;
    for (const auto& candidate : candidates) {
        const auto map_key = candidate.key;
        auto [it, inserted] = group_index.emplace(map_key, report.claims.size());
        if (inserted) {
            ExtractedClaim claim;
            claim.text = candidate.text;
            claim.normalized = candidate.key;
            claim.negated = candidate.negated;
            report.claims.push_back(std::move(claim));
        }
        auto& claim = report.claims[it->second];
        const auto duplicate = std::find_if(claim.evidence.begin(), claim.evidence.end(),
            [&](const ClaimEvidence& e) { return e.url == candidate.evidence.url; });
        if (duplicate == claim.evidence.end())
            claim.evidence.push_back(candidate.evidence);
    }

    for (auto& claim : report.claims) {
        std::set<std::string> hosts;
        bool positive = false, negative = false, official = false;
        for (const auto& evidence : claim.evidence) {
            hosts.insert(host_of(evidence.url));
            official = official || authoritative_host(host_of(evidence.url));
            const auto matching = std::find_if(candidates.begin(), candidates.end(),
                [&](const Candidate& c) {
                    return c.key == claim.normalized && c.evidence.url == evidence.url;
                });
            if (matching != candidates.end()) {
                positive = positive || !matching->negated;
                negative = negative || matching->negated;
            }
        }

        if (positive && negative) {
            claim.status = ClaimStatus::Contradicted;
            claim.confidence = 0.0;
            ++report.contradicted;
        } else if (hosts.size() >= 2) {
            claim.status = ClaimStatus::Corroborated;
            claim.confidence = std::min(0.99, 0.70 + 0.08 * static_cast<double>(hosts.size() - 2) +
                                       (official ? 0.08 : 0.0));
            ++report.corroborated;
            report.training_examples.push_back({
                "Verify the following technical statement using its cited evidence: " + claim.text,
                claim.text, claim.evidence
            });
        } else {
            claim.status = ClaimStatus::Unverified;
            claim.confidence = official ? 0.55 : 0.35;
            ++report.unverified;
        }
    }
    return report;
}

} // namespace nexcomp::research
