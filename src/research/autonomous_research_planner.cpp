#include "nexcomp/research/autonomous_research_planner.hpp"

#include "nexcomp/core/knowledge_retrieval.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace nexcomp::research {
namespace {

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

std::string safe_fts_query(const std::string& value) {
    std::vector<std::string> terms;
    std::unordered_set<std::string> seen;
    std::string token;
    auto flush = [&] {
        if (token.size() > 1 && seen.insert(token).second && terms.size() < 16)
            terms.push_back(token);
        token.clear();
    };
    for (const unsigned char ch : value) {
        if (std::isalnum(ch) || ch >= 0x80)
            token.push_back(static_cast<char>(ch < 0x80 ? std::tolower(ch) : ch));
        else
            flush();
    }
    flush();
    std::string query;
    for (const auto& term : terms) {
        if (!query.empty()) query += " OR ";
        query += '"';
        query += term;
        query += '"';
    }
    return query;
}

std::uint64_t stable_hash(std::string_view value) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char ch : value) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string make_plan_key(const std::string& objective) {
    std::ostringstream out;
    out << "research-plan/" << std::hex << stable_hash(objective);
    return out.str();
}

std::string step_content(const ResearchPlan& plan, const ResearchPlanStep& step) {
    std::ostringstream out;
    out << "Objective: " << plan.objective << "\n"
        << "Step: " << step.id << " - " << step.title << "\n"
        << "Action: " << to_string(step.action) << "\n"
        << "Rationale: " << step.rationale << "\n"
        << "Query: " << step.query << "\n"
        << "Priority: " << step.priority << "\n"
        << "Dependencies:";
    for (const auto dependency : step.dependencies) out << " " << dependency;
    out << "\nExternal access: " << (step.requires_external_access ? "yes" : "no");
    return out.str();
}

void add_step(ResearchPlan& plan, std::size_t maximum,
              ResearchAction action, std::string title, std::string rationale,
              std::string query, double priority, bool external = false) {
    if (plan.steps.size() >= maximum) {
        plan.truncated = true;
        return;
    }
    ResearchPlanStep step;
    step.id = plan.steps.size() + 1;
    step.action = action;
    step.title = std::move(title);
    step.rationale = std::move(rationale);
    step.query = std::move(query);
    step.priority = priority;
    step.requires_external_access = external;
    if (!plan.steps.empty()) step.dependencies.push_back(plan.steps.back().id);
    plan.steps.push_back(std::move(step));
}

} // namespace

const char* to_string(ResearchAction action) noexcept {
    switch (action) {
        case ResearchAction::DefineScope: return "define_scope";
        case ResearchAction::RecallMemory: return "recall_memory";
        case ResearchAction::InspectIndexedKnowledge: return "inspect_indexed_knowledge";
        case ResearchAction::IdentifyGaps: return "identify_gaps";
        case ResearchAction::DiscoverSources: return "discover_sources";
        case ResearchAction::AcquireSources: return "acquire_sources";
        case ResearchAction::ExtractClaims: return "extract_claims";
        case ResearchAction::ValidateEvidence: return "validate_evidence";
        case ResearchAction::DesignExperiments: return "design_experiments";
        case ResearchAction::ConsolidateFindings: return "consolidate_findings";
        case ResearchAction::Reassess: return "reassess";
    }
    return "unknown";
}

AutonomousResearchPlanner::AutonomousResearchPlanner(
    const KnowledgeBase& knowledge, PersistentMemory& memory,
    SourceDiscoveryEngine::Fetch fetch)
    : knowledge_(knowledge), memory_(memory),
      source_discovery_(std::move(fetch)) {}

ResearchPlan AutonomousResearchPlanner::plan(
    const std::string& objective, const ResearchPlanOptions& options) const {
    ResearchPlan report;
    report.objective = trim(objective);
    if (report.objective.empty())
        throw std::invalid_argument("Research objective cannot be empty");
    if (options.max_steps == 0 || options.max_steps > 32)
        throw std::invalid_argument("Research plan step limit must be between 1 and 32");
    if (options.max_sources == 0 || options.max_sources > 64)
        throw std::invalid_argument("Research source limit must be between 1 and 64");
    if (options.max_memory_items == 0 || options.max_memory_items > 100)
        throw std::invalid_argument("Research memory limit must be between 1 and 100");

    report.plan_key = make_plan_key(report.objective);

    KnowledgeRetrievalOptions retrieval_options;
    retrieval_options.max_results = options.max_memory_items;
    retrieval_options.max_candidates = std::max<std::size_t>(options.max_memory_items, 40);
    retrieval_options.max_context_bytes = 32 * 1024;
    const auto context = KnowledgeRetriever{}.retrieve(
        memory_, report.objective, retrieval_options);
    report.memory_matches = context.memories.size();
    for (const auto& item : context.memories)
        report.relevant_memories.push_back(item.entry);
    report.diagnostics.insert(report.diagnostics.end(),
        context.diagnostics.begin(), context.diagnostics.end());

    const auto document_query = safe_fts_query(report.objective);
    if (!document_query.empty())
        report.relevant_documents = knowledge_.search(document_query, 20);
    report.indexed_documents = report.relevant_documents.size();

    SourceDiscoveryOptions discovery_options;
    discovery_options.max_results = options.max_sources;
    discovery_options.github_results = std::min<std::size_t>(options.max_sources, 20);
    discovery_options.include_github = options.include_github;
    const auto sources = source_discovery_.discover(report.objective, discovery_options);
    report.candidate_sources = sources.candidates;
    if (!sources.diagnostic.empty()) report.diagnostics.push_back(sources.diagnostic);

    if (report.memory_matches == 0)
        report.knowledge_gaps.push_back("No relevant records were found in persistent memory.");
    if (report.indexed_documents == 0)
        report.knowledge_gaps.push_back("No indexed documents currently match the objective.");
    if (report.candidate_sources.empty())
        report.knowledge_gaps.push_back("No candidate external sources were discovered.");
    report.knowledge_gaps.push_back(
        "Experimental evidence has not yet been evaluated for this objective.");
    report.knowledge_gaps.push_back(
        "Retrieved claims still require provenance checks and independent corroboration.");

    const auto max_steps = options.max_steps;
    add_step(report, max_steps, ResearchAction::DefineScope,
        "Define scope and research questions",
        "Convert the objective into answerable questions and explicit success criteria.",
        report.objective, 1.0);
    add_step(report, max_steps, ResearchAction::RecallMemory,
        "Recall existing knowledge",
        report.memory_matches == 0
            ? "No matching persistent memories were retrieved; establish a baseline."
            : "Review matching memories, confidence, versions and source provenance.",
        report.objective, 0.98);
    add_step(report, max_steps, ResearchAction::InspectIndexedKnowledge,
        "Inspect indexed documents",
        report.indexed_documents == 0
            ? "The local document index has no matching records; external acquisition is needed."
            : "Review matching indexed documents and preserve their source URLs and timestamps.",
        report.objective, 0.94);
    add_step(report, max_steps, ResearchAction::IdentifyGaps,
        "Prioritize knowledge gaps",
        "Separate known information from missing, unverified and experimentally unsupported claims.",
        report.objective, 0.93);
    add_step(report, max_steps, ResearchAction::DiscoverSources,
        "Discover authoritative sources",
        report.candidate_sources.empty()
            ? "Broaden the query and search official documentation, specifications and repositories."
            : "Evaluate candidate sources by relevance, source type and trust heuristic.",
        report.objective, 0.90, true);
    add_step(report, max_steps, ResearchAction::AcquireSources,
        "Acquire selected source material",
        "Fetch only approved, bounded sources; retain URLs, timestamps and retrieval diagnostics.",
        report.objective, 0.86, true);
    add_step(report, max_steps, ResearchAction::ExtractClaims,
        "Extract claims and technical facts",
        "Extract atomic claims with exact source provenance; keep unverified claims explicitly marked.",
        report.objective, 0.82);
    add_step(report, max_steps, ResearchAction::ValidateEvidence,
        "Validate and corroborate evidence",
        "Check independent sources, contradictions, recency and source authority before accepting claims.",
        report.objective, 0.88);
    add_step(report, max_steps, ResearchAction::DesignExperiments,
        "Design validation experiments",
        "Turn unresolved technical questions into safe, reproducible experiments with measurable outcomes.",
        report.objective, 0.78);
    add_step(report, max_steps, ResearchAction::ConsolidateFindings,
        "Consolidate findings into memory",
        "Store validated conclusions with provenance, confidence and links to supporting evidence.",
        report.objective, 0.74);
    add_step(report, max_steps, ResearchAction::Reassess,
        "Reassess gaps and plan the next cycle",
        "Compare remaining gaps against the objective and schedule the highest-value follow-up research.",
        report.objective, 0.72);

    if (report.truncated)
        report.diagnostics.push_back("Plan steps were truncated by the configured maximum.");

    if (options.persist_plan) {
        for (const auto& step : report.steps) {
            const auto key = report.plan_key + "/step/" + std::to_string(step.id);
            const auto content = step_content(report, step);
            (void)memory_.remember("research_plan_step", key, content, 0.85,
                                   "autonomous-research-planner");
            if (!step.dependencies.empty()) {
                const auto previous = report.plan_key + "/step/" +
                    std::to_string(step.dependencies.front());
                (void)memory_.relate(previous, "precedes", key);
            }
        }
        report.persisted = true;
    }
    return report;
}

} // namespace nexcomp::research
