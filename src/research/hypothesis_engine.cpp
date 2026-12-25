#include "nexcomp/research/hypothesis_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace nexcomp::research {
namespace {

std::uint64_t stable_hash(std::string_view value) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char ch : value) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string make_id(const std::string& plan_key, const std::string& statement) {
    std::ostringstream out;
    out << "hypothesis/" << std::hex << stable_hash(plan_key + "|" + statement);
    return out.str();
}

std::string serialize(const Hypothesis& hypothesis) {
    std::ostringstream out;
    out << "Statement: " << hypothesis.statement << "\n"
        << "Rationale: " << hypothesis.rationale << "\n"
        << "Test method: " << hypothesis.test_method << "\n"
        << "Expected observation: " << hypothesis.expected_observation << "\n"
        << "Priority: " << hypothesis.priority << "\n"
        << "Status: " << to_string(hypothesis.status) << "\n"
        << "Supporting weight: " << hypothesis.supporting_weight << "\n"
        << "Refuting weight: " << hypothesis.refuting_weight << "\n"
        << "Evidence count: " << hypothesis.evidence.size();
    return out.str();
}

void persist_hypothesis(PersistentMemory& memory, const Hypothesis& hypothesis) {
    (void)memory.remember("research_hypothesis", hypothesis.id,
                          serialize(hypothesis), 0.8, "hypothesis-engine");
}

void recompute(Hypothesis& hypothesis) {
    hypothesis.supporting_weight = 0.0;
    hypothesis.refuting_weight = 0.0;
    for (const auto& item : hypothesis.evidence) {
        if (item.polarity == EvidencePolarity::Supports)
            hypothesis.supporting_weight += item.confidence;
        else if (item.polarity == EvidencePolarity::Refutes)
            hypothesis.refuting_weight += item.confidence;
    }

    const double decisive = hypothesis.supporting_weight + hypothesis.refuting_weight;
    if (decisive >= 1.0 && hypothesis.supporting_weight >= 0.75 &&
        hypothesis.supporting_weight >= hypothesis.refuting_weight * 3.0) {
        hypothesis.status = HypothesisStatus::Supported;
    } else if (decisive >= 1.0 && hypothesis.refuting_weight >= 0.75 &&
               hypothesis.refuting_weight >= hypothesis.supporting_weight * 3.0) {
        hypothesis.status = HypothesisStatus::Refuted;
    } else if (!hypothesis.evidence.empty()) {
        hypothesis.status = HypothesisStatus::Inconclusive;
    } else {
        hypothesis.status = HypothesisStatus::Proposed;
    }
}

} // namespace

const char* to_string(HypothesisStatus status) noexcept {
    switch (status) {
        case HypothesisStatus::Proposed: return "proposed";
        case HypothesisStatus::Supported: return "supported";
        case HypothesisStatus::Refuted: return "refuted";
        case HypothesisStatus::Inconclusive: return "inconclusive";
    }
    return "unknown";
}

const char* to_string(EvidencePolarity polarity) noexcept {
    switch (polarity) {
        case EvidencePolarity::Supports: return "supports";
        case EvidencePolarity::Refutes: return "refutes";
        case EvidencePolarity::Neutral: return "neutral";
    }
    return "unknown";
}

std::vector<Hypothesis> HypothesisEngine::generate(
    const ResearchPlan& plan, const HypothesisOptions& options) const {
    if (plan.objective.empty())
        throw std::invalid_argument("Research plan objective cannot be empty");
    if (options.max_hypotheses == 0 || options.max_hypotheses > 32)
        throw std::invalid_argument("Hypothesis limit must be between 1 and 32");

    std::vector<Hypothesis> result;
    auto append = [&](std::string statement, std::string rationale,
                      std::string test, std::string expected, double priority) {
        if (result.size() >= options.max_hypotheses) return;
        Hypothesis item;
        item.statement = std::move(statement);
        item.rationale = std::move(rationale);
        item.test_method = std::move(test);
        item.expected_observation = std::move(expected);
        item.priority = std::clamp(priority, 0.0, 1.0);
        item.id = make_id(plan.plan_key.empty() ? plan.objective : plan.plan_key,
                          item.statement);
        result.push_back(std::move(item));
    };

    if (!plan.candidate_sources.empty()) {
        append("At least one discovered candidate source contains directly applicable evidence for: " +
                   plan.objective,
               "The research planner found candidate sources, but discovery ranking is not evidence of relevance or correctness.",
               "Acquire a bounded sample of candidates, inspect the relevant passages and record exact URLs and retrieval dates.",
               "A source contains a directly relevant, attributable claim that can be independently checked.",
               0.88);
    }

    if (!plan.relevant_documents.empty()) {
        append("The indexed documents contain claims that can answer at least one research question about: " +
                   plan.objective,
               "Matching indexed documents exist; lexical retrieval alone does not establish that their contents answer the objective.",
               "Extract atomic claims from matching documents and assess their relevance, provenance and agreement with independent sources.",
               "At least one extracted claim is directly relevant and has traceable source provenance.",
               0.84);
    }

    for (const auto& gap : plan.knowledge_gaps) {
        append("Resolving this identified gap will reduce uncertainty about '" +
                   plan.objective + "': " + gap,
               "The planner explicitly identified this unresolved area; the proposition remains provisional until measured.",
               "Define an observable success criterion for the gap, acquire independent evidence or run a reproducible experiment, and compare the result with the criterion.",
               "The predefined criterion is met and the gap can be narrowed or closed using recorded evidence.",
               0.76);
    }

    if (result.empty()) {
        append("The current research plan contains enough traceable evidence to formulate a focused validation question about: " +
                   plan.objective,
               "No explicit gaps or retrieved materials were supplied; a validation question must be established before drawing a conclusion.",
               "Inspect the objective, retrieve independent source material and define a falsifiable acceptance criterion.",
               "A measurable claim and a reproducible validation procedure can be stated.",
               0.55);
    }

    std::stable_sort(result.begin(), result.end(),
        [](const Hypothesis& left, const Hypothesis& right) {
            if (left.priority != right.priority) return left.priority > right.priority;
            return left.id < right.id;
        });

    if (options.persist) {
        for (const auto& item : result) persist_hypothesis(memory_, item);
    }
    return result;
}

void HypothesisEngine::add_evidence(
    Hypothesis& hypothesis, const HypothesisEvidence& evidence) const {
    if (hypothesis.id.empty() || hypothesis.statement.empty())
        throw std::invalid_argument("Hypothesis must have an ID and statement");
    if (evidence.statement.empty() || evidence.source.empty())
        throw std::invalid_argument("Evidence statement and source are required");
    if (!std::isfinite(evidence.confidence) ||
        evidence.confidence <= 0.0 || evidence.confidence > 1.0)
        throw std::invalid_argument("Evidence confidence must be in (0, 1]");
    if (hypothesis.evidence.size() >= 64)
        throw std::invalid_argument("Hypothesis evidence limit (64) reached");

    hypothesis.evidence.push_back(evidence);
    recompute(hypothesis);

    const auto evidence_key = hypothesis.id + "/evidence/" +
        std::to_string(hypothesis.evidence.size());
    std::ostringstream content;
    content << "Polarity: " << to_string(evidence.polarity) << "\n"
            << "Statement: " << evidence.statement << "\n"
            << "Confidence: " << evidence.confidence << "\n"
            << "Hypothesis: " << hypothesis.statement;
    (void)memory_.remember("hypothesis_evidence", evidence_key, content.str(),
                           evidence.confidence, evidence.source);
    (void)memory_.relate(hypothesis.id,
        evidence.polarity == EvidencePolarity::Supports ? "supported_by" :
        evidence.polarity == EvidencePolarity::Refutes ? "refuted_by" : "has_evidence",
        evidence_key);
    persist_hypothesis(memory_, hypothesis);
}

} // namespace nexcomp::research
