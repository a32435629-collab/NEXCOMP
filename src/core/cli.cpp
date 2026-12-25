#include "nexcomp/core/cli.hpp"
#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/core/persistent_memory.hpp"
#include "nexcomp/core/knowledge_retrieval.hpp"
#include "nexcomp/core/knowledge_graph.hpp"
#include "nexcomp/core/knowledge_graph_intelligence.hpp"
#include "nexcomp/core/reasoning.hpp"
#include "nexcomp/core/self_monitoring.hpp"
#include "nexcomp/core/autonomous_planning.hpp"
#include "nexcomp/core/autonomous_runtime.hpp"
#include "nexcomp/core/self_improvement.hpp"
#include "nexcomp/msvc/compatibility.hpp"
#include "nexcomp/msvc/toolchain_scanner.hpp"
#include "nexcomp/net/http_client.hpp"
#include "nexcomp/research/html_extractor.hpp"
#include "nexcomp/research/knowledge_extraction.hpp"
#include "nexcomp/research/language_knowledge.hpp"
#include "nexcomp/research/semantic_language.hpp"
#include "nexcomp/research/autonomous_language_learning.hpp"
#include "nexcomp/research/msvc_research.hpp"
#include "nexcomp/research/source_discovery.hpp"
#include "nexcomp/research/repository_analysis.hpp"
#include "nexcomp/research/web_research.hpp"
#include "nexcomp/research/autonomous_research_planner.hpp"
#include "nexcomp/research/hypothesis_engine.hpp"
#include "nexcomp/research/experiment_engine.hpp"
#include "nexcomp/research/research_intelligence.hpp"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace nexcomp {
namespace {
std::string db_path() {
    if (auto* p = std::getenv("NEXCOMP_DB")) return p;
#ifdef _WIN32
    if (auto* p = std::getenv("USERPROFILE"))
        return (std::filesystem::path(p) / ".nexcomp" / "knowledge.db").string();
#endif
    if (auto* p = std::getenv("HOME"))
        return (std::filesystem::path(p) / ".nexcomp" / "knowledge.db").string();
    return "nexcomp-knowledge.db";
}
void help() {
    std::cout
        << "NEXCOMP 0.3.0 - native C++20 MSVC research assistant\n\n"
        << "Commands:\n"
        << "  nexcomp console                       Start interactive console\n"
        << "  nexcomp research msvc                 Research official MSVC documentation\n"
        << "  nexcomp research web <seed-url>        Crawl a bounded same-origin site\n"
        << "  nexcomp research plan <objective>       Build and persist an autonomous research plan\n"
        << "  nexcomp research hypotheses <objective> Generate and rank testable hypotheses\n"
        << "  nexcomp research experiments            List recorded experiment runs\n"
        << "  nexcomp research intelligence [goal]    Synthesize findings and evidence patterns\n"
        << "  nexcomp self-monitor                   Inspect persistent system state\n"
        << "  nexcomp autoplan [objective]            Generate a state-aware task plan\n"
        << "  nexcomp autoplan --replan <plan-key>    Replan from a previous plan\n"
        << "  nexcomp improve [objective]              Inspect and evaluate safe improvements\n"
        << "  nexcomp autonomous [objective]           Run one bounded autonomous cycle\n"
        << "  nexcomp discover <topic>               Discover official docs and GitHub sources\n"
        << "  nexcomp analyze-repo <owner/name>       Analyze a public GitHub repository\n"
        << "  nexcomp research discover <topic>      Discover and crawl candidate sources\n"
        << "  nexcomp study <url>                   Download and index one public page\n"
        << "  nexcomp languages                     List supported language profiles\n"
        << "  nexcomp study-language <name>         Study official language documentation\n"
        << "  nexcomp learn-language <name>         Extract, validate and version language facts\n"
        << "  nexcomp analyze-language <name>       Analyze language semantics from its profile\n"
        << "  nexcomp compare-languages <A> <B>     Compare two language profiles\n"
        << "  nexcomp extract                       Extract and validate stored knowledge\n"
        << "  nexcomp ask <query>                   Ask the evidence-grounded reasoning core\n"
        << "  nexcomp compat <obj> <lib> <linker> [--ltcg]  Check toolset compatibility\n"
        << "  nexcomp toolchains [vs-root]           Scan installed MSVC toolchains\n"
        << "  nexcomp sources                       List indexed pages\n"
        << "  nexcomp memory <add|search|context|graph|path|communities|list|relate|stats>  Manage persistent memory\n"
        << "  nexcomp stats                         Show database statistics\n"
        << "  nexcomp --version                     Show version\n";
}
void study_url(KnowledgeBase& db, const std::string& url) {
    std::cout << "[NEXCOMP] Fetching " << url << '\n';
    const auto response = HttpClient{}.get(url);
    if (response.status < 200 || response.status >= 300)
        throw std::runtime_error("HTTP status " + std::to_string(response.status));
    const auto page = extract_html(response.body);
    if (db.save(url, page.title.empty() ? url : page.title, page.text))
        std::cout << "Indexed: " << page.title << '\n';
    else
        std::cout << "Skipped: duplicate or insufficient text\n";
}
int research_topic(KnowledgeBase& db, const std::string& topic) {
    if (topic != "msvc" && topic != "MSVC" && topic != "microsoft-cpp") {
        std::cerr << "Unknown research topic: " << topic << "\n"
                  << "Available topic: msvc\n";
        return 2;
    }

    std::cout << "[NEXCOMP] Starting bounded MSVC research.\n"
              << "Scope: Visual Studio 2015/v140 through the latest MSVC stable and preview releases.\n"
              << "Sources: official Microsoft documentation and C++ team release notes.\n\n";

    const auto report = research::study_msvc(db);
    for (const auto& item : report.items) {
        std::cout << '[' << item.status << "] " << item.title << "\n"
                  << "  " << item.url << "\n";
        if (!item.detail.empty()) std::cout << "  " << item.detail << "\n";
    }

    std::cout << "\nResearch pass finished:"
              << "\n  Indexed: " << report.indexed
              << "\n  Skipped/unchanged: " << report.skipped
              << "\n  Failed: " << report.failed << '\n'
              << "Use: nexcomp ask \"MSVC compiler versions, toolchain architecture and binary compatibility\"\n";

    return report.indexed > 0 || report.skipped > 0 ? 0 : 1;
}

int research_web(KnowledgeBase& db, const std::string& seed_url) {
    research::WebResearchOptions options;
    options.max_pages = 12;
    options.max_depth = 2;
    const auto report = research::WebResearchEngine(db).run({seed_url}, options);
    for (const auto& item : report.items) {
        std::cout << '[' << item.status << "] " << item.title
                  << " | depth=" << item.depth << "\n  " << item.url << '\n';
    }
    std::cout << "\nWeb research finished:"
              << "\n  Indexed: " << report.indexed
              << "\n  Skipped: " << report.skipped
              << "\n  Robots blocked: " << report.blocked
              << "\n  Failed: " << report.failed << '\n';
    return report.indexed > 0 || report.skipped > 0 ? 0 : 1;
}


int discover_sources(KnowledgeBase& db, const std::string& topic, bool crawl) {
    research::SourceDiscoveryOptions discovery_options;
    discovery_options.max_results = 12;
    const auto report = research::SourceDiscoveryEngine{}.discover(topic, discovery_options);
    std::cout << "[NEXCOMP] Source discovery: " << report.topic << '\n'
              << "  Curated catalog: " << (report.catalog_searched ? "yes" : "no") << '\n'
              << "  GitHub Search: " << (report.github_succeeded ? "available" :
                    (report.github_searched ? "unavailable" : "disabled")) << '\n';
    if (!report.diagnostic.empty()) std::cout << "  Note: " << report.diagnostic << '\n';
    for (std::size_t i = 0; i < report.candidates.size(); ++i) {
        const auto& item = report.candidates[i];
        std::cout << "  [" << (i + 1) << "] " << item.title
                  << " | relevance=" << item.relevance
                  << " trust=" << item.trust;
        if (item.popularity) std::cout << " stars=" << item.popularity;
        std::cout << "\n     " << item.url << '\n';
    }
    if (!crawl) return report.candidates.empty() ? 1 : 0;
    if (report.candidates.empty()) return 1;

    std::vector<std::string> seeds;
    for (const auto& item : report.candidates) seeds.push_back(item.url);
    research::WebResearchOptions options;
    options.max_pages = 12;
    options.max_depth = 1;
    const auto crawled = research::WebResearchEngine(db).run(seeds, options);
    std::cout << "\nResearch results: indexed=" << crawled.indexed
              << " skipped=" << crawled.skipped
              << " blocked=" << crawled.blocked
              << " failed=" << crawled.failed << '\n';
    return crawled.indexed > 0 || crawled.skipped > 0 ? 0 : 1;
}


int analyze_repository(const std::string& repository) {
    research::RepositoryAnalysisOptions options;
    options.max_tree_entries = 4000;
    options.max_source_files = 32;
    options.max_file_bytes = 128 * 1024;
    options.max_total_source_bytes = 1024 * 1024;
    const auto report = research::RepositoryAnalyzer{}.analyze(repository, options);
    if (!report.diagnostics.empty() && report.tree_entries == 0) {
        for (const auto& diagnostic : report.diagnostics)
            std::cerr << "[NEXCOMP] " << diagnostic << '\n';
        return 1;
    }

    std::cout << "[NEXCOMP] Repository analysis: " << report.repository
              << "\n  Default branch: " << report.default_branch
              << "\n  Tree entries: " << report.tree_entries
              << "\n  Directories: " << report.directories.size()
              << "\n  Source files: " << report.source_files
              << "\n  Headers: " << report.header_files
              << "\n  Documentation: " << report.documentation_files
              << "\n  Specifications: " << report.specification_files
              << "\n  Build manifests: " << report.manifest_files
              << "\n  Analyzed files: " << report.analyzed_source_files
              << "\n  Downloaded source bytes: " << report.downloaded_source_bytes
              << "\n  Include references: " << report.include_references.size()
              << "\n  Functions: " << report.code_analysis.functions
              << "\n  Classes: " << report.code_analysis.classes
              << "\n  Structs: " << report.code_analysis.structs
              << "\n  Enums: " << report.code_analysis.enums
              << "\n  Namespaces/modules: " << report.code_analysis.namespaces
              << "\n  Function definitions: " << report.code_analysis.definitions
              << "\n  Function declarations: " << report.code_analysis.declarations
              << "\n  Call references: " << report.code_analysis.calls.size()
              << "\n  Type references: " << report.code_analysis.type_references.size()
              << "\n  Architecture nodes: " << report.architecture.nodes.size()
              << "\n  Architecture edges: " << report.architecture.edges.size()
              << "\n  Dependency cycles: " << report.architecture.cycles.size()
              << "\n  Architecture layers: " << report.architecture.layers.size()
              << "\n  Architecture hotspots: " << report.architecture.hotspots.size()
              << "\n  Semantic errors: " << report.semantic_architecture.errors
              << "\n  Semantic warnings: " << report.semantic_architecture.warnings
              << "\n  Code intelligence errors: " << report.code_intelligence.errors
              << "\n  Code intelligence warnings: " << report.code_intelligence.warnings
              << "\n  Cross-language candidates: " << report.cross_language_intelligence.cross_language_concepts
              << "\n  Cross-language symbols examined: " << report.cross_language_intelligence.symbols_examined << '\n';

    std::cout << "\nLanguages:\n";
    for (const auto& [language, count] : report.languages)
        std::cout << "  " << language << ": " << count << '\n';
    std::cout << "\nEntry points:\n";
    for (const auto& path : report.entry_points) std::cout << "  " << path << '\n';
    std::cout << "\nBuild manifests:\n";
    for (const auto& path : report.manifests) std::cout << "  " << path << '\n';
    std::cout << "\nCode symbols:\n";
    for (const auto& symbol : report.code_analysis.symbols)
        std::cout << "  [" << symbol.kind << "] " << symbol.name << " | "
                  << symbol.file << ':' << symbol.line
                  << (symbol.definition ? " | definition" : " | declaration") << '\n';
    std::cout << "\nCall references:\n";
    for (const auto& call : report.code_analysis.calls)
        std::cout << "  " << call.file << ':' << call.line << " -> " << call.callee << '\n';
    std::cout << "\nInclude relationships:\n";
    for (const auto& edge : report.include_references) {
        std::cout << "  " << edge.from << " -> " << edge.requested;
        if (!edge.resolved.empty()) std::cout << " [" << edge.resolved << ']';
        std::cout << '\n';
    }
    std::cout << "\nArchitecture layers:\n";
    for (const auto& layer : report.architecture.layers) std::cout << "  " << layer << '\n';
    std::cout << "\nDependency cycles:\n";
    if (report.architecture.cycles.empty()) std::cout << "  None detected\n";
    for (const auto& cycle : report.architecture.cycles) {
        std::cout << "  [cycle]";
        for (const auto& path : cycle.files) std::cout << " " << path;
        std::cout << '\n';
    }
    std::cout << "\nArchitecture hotspots (degree centrality):\n";
    for (const auto& hotspot : report.architecture.hotspots)
        std::cout << "  " << hotspot.path << " | score=" << hotspot.score
                  << " | " << hotspot.reason << '\n';
    std::cout << "\nDependency graph edges:\n";
    for (const auto& edge : report.architecture.edges)
        std::cout << "  [" << edge.kind << "] " << edge.from << " -> " << edge.to
                  << (edge.line ? " | line " + std::to_string(edge.line) : "") << '\n';
    if (!report.architecture.diagnostics.empty()) {
        std::cout << "\nArchitecture diagnostics:\n";
        for (const auto& diagnostic : report.architecture.diagnostics)
            std::cout << "  " << diagnostic << '\n';
    }
    std::cout << "\nSemantic architecture findings:\n";
    if (report.semantic_architecture.findings.empty()) std::cout << "  None detected\n";
    for (const auto& finding : report.semantic_architecture.findings) {
        const char* severity = finding.severity == research::SemanticSeverity::Error ? "ERROR" :
            finding.severity == research::SemanticSeverity::Warning ? "WARNING" : "INFO";
        std::cout << "  [" << severity << "] " << finding.rule << " " << finding.primary_file;
        if (finding.line) std::cout << ":" << finding.line;
        if (!finding.related_file.empty()) std::cout << " -> " << finding.related_file;
        std::cout << " | " << finding.message << '\n';
    }
    if (report.semantic_architecture.truncated) std::cout << "  Findings truncated by configured limit\n";
    std::cout << "\nDeep code intelligence issues:\n";
    if (report.code_intelligence.issues.empty()) std::cout << "  None detected\n";
    for (const auto& issue : report.code_intelligence.issues) {
        const char* severity = issue.severity == research::CodeIssueSeverity::Error ? "ERROR" :
            issue.severity == research::CodeIssueSeverity::Warning ? "WARNING" : "INFO";
        std::cout << "  [" << severity << "] " << issue.rule << " " << issue.file;
        if (issue.line) std::cout << ":" << issue.line;
        if (!issue.symbol.empty()) std::cout << " | " << issue.symbol;
        std::cout << " | " << issue.message << '\n';
    }
    if (report.code_intelligence.truncated) std::cout << "  Issues truncated by configured limit\n";
    std::cout << "\nCross-language concept candidates:\n";
    if (report.cross_language_intelligence.concepts.empty()) std::cout << "  None detected\n";
    for (const auto& group : report.cross_language_intelligence.concepts) {
        std::cout << "  [" << group.canonical_kind << "] " << group.key << " | languages:";
        for (const auto& language : group.languages) std::cout << " " << language;
        std::cout << '\n';
        for (const auto& variant : group.variants)
            std::cout << "    " << variant.language << ": " << variant.name
                      << " | " << variant.file << ':' << variant.line << '\n';
    }
    for (const auto& diagnostic : report.cross_language_intelligence.diagnostics)
        std::cout << "  Note: " << diagnostic << '\n';
    if (!report.diagnostics.empty()) {
        std::cout << "\nDiagnostics:\n";
        for (const auto& diagnostic : report.diagnostics)
            std::cout << "  " << diagnostic << '\n';
    }
    return 0;
}

int extract_knowledge(const KnowledgeBase& db) {
    const auto report = research::KnowledgeExtractionEngine(db).run();
    std::cout << "[NEXCOMP] Knowledge extraction report\n"
              << "  Claims: " << report.claims.size() << "\n"
              << "  Corroborated: " << report.corroborated << "\n"
              << "  Contradicted: " << report.contradicted << "\n"
              << "  Unverified: " << report.unverified << "\n"
              << "  Code examples: " << report.code_examples.size() << "\n"
              << "  Training candidates: " << report.training_examples.size() << "\n";
    for (const auto& claim : report.claims) {
        const char* status = claim.status == research::ClaimStatus::Corroborated ? "CORROBORATED" :
            claim.status == research::ClaimStatus::Contradicted ? "CONTRADICTED" : "UNVERIFIED";
        std::cout << "[" << status << "] confidence=" << claim.confidence
                  << " sources=" << claim.evidence.size() << " " << claim.text << "\n";
        for (const auto& evidence : claim.evidence)
            std::cout << "  " << evidence.url << "\n";
    }
    return report.claims.empty() ? 1 : 0;
}

void ask_question(const KnowledgeBase& db, const std::string& question) {
    const auto result = ReasoningCore{}.think(db, question);
    std::cout << result.response << '\n';
}
void print_languages() {
    const auto profiles = research::LanguageKnowledgeEngine{}.languages();
    std::cout << "[NEXCOMP] Curated language profiles: " << profiles.size() << '\n';
    for (const auto& profile : profiles)
        std::cout << "  " << profile.name << " [" << profile.id << "]"
                  << " | " << profile.paradigm << '\n';
}
int study_language(KnowledgeBase& db, const std::string& name) {
    const auto report = research::LanguageKnowledgeEngine{}.study(db, name);
    if (!report.recognized) {
        std::cerr << "[NEXCOMP] Unknown language: " << name
                  << "\nUse: nexcomp languages\n";
        return 2;
    }
    const auto& profile = report.profile;
    std::cout << "[NEXCOMP] Language knowledge: " << profile.name
              << " [" << profile.id << "]\n"
              << "  Paradigm: " << profile.paradigm << "\n"
              << "  Type system: " << profile.type_system << "\n"
              << "  Memory: " << profile.memory_model << "\n"
              << "  Execution: " << profile.execution_model << "\n"
              << "  Extensions:";
    for (const auto& extension : profile.extensions) std::cout << " " << extension;
    std::cout << "\n\nCore constructs:\n";
    for (const auto& construct : profile.constructs)
        std::cout << "  " << construct.category << ": " << construct.description << '\n';
    std::cout << "\nOfficial documentation acquisition:"
              << "\n  Indexed: " << report.research.indexed
              << "\n  Unchanged/skipped: " << report.research.skipped
              << "\n  Robots blocked: " << report.research.blocked
              << "\n  Failed: " << report.research.failed << '\n';
    for (const auto& item : report.research.items)
        std::cout << "  [" << item.status << "] " << item.title << " | " << item.url << '\n';
    for (const auto& diagnostic : report.diagnostics)
        std::cout << "  Note: " << diagnostic << '\n';
    return report.research.indexed || report.research.skipped ? 0 : 1;
}

int learn_language(const KnowledgeBase& db, const std::string& name) {
    research::LanguageProfile profile;
    if (!research::LanguageKnowledgeEngine{}.resolve(name, profile)) {
        std::cerr << "[NEXCOMP] Unknown language: " << name << "\nUse: nexcomp languages\n";
        return 2;
    }
    const auto report = research::AutonomousLanguageLearningEngine{}.learn(
        db, profile.id, db_path() + ".language-versions.db");
    std::cout << "[NEXCOMP] Autonomous language learning: " << profile.name
              << " [" << profile.id << "]\n"
              << "  Documents examined: " << report.documents_examined << "\n"
              << "  Facts extracted: " << report.candidate_facts << "\n"
              << "  Corroborated: " << report.corroborated_facts << "\n"
              << "  Unverified: " << report.unverified_facts << "\n"
              << "  Rejected: " << report.rejected_facts << "\n"
              << "  New knowledge revisions: " << report.new_versions << "\n";
    for (const auto& fact : report.facts) {
        std::cout << "  [" << research::language_fact_category_name(fact.category) << "] "
                  << (fact.corroborated ? "CORROBORATED" : "UNVERIFIED")
                  << " v" << fact.version << " confidence=" << fact.confidence
                  << " sources=" << fact.evidence.size() << " | " << fact.text << "\n";
        for (const auto& evidence : fact.evidence)
            std::cout << "    " << evidence.url << "\n";
    }
    for (const auto& diagnostic : report.diagnostics)
        std::cout << "  Note: " << diagnostic << "\n";
    return report.facts.empty() ? 1 : 0;
}

int analyze_language(const std::string& name) {
    const auto report = research::SemanticLanguageEngine{}.analyze(name);
    if (!report.recognized) {
        for (const auto& diagnostic : report.diagnostics) std::cerr << "[NEXCOMP] " << diagnostic << '\n';
        return 2;
    }
    std::cout << "[NEXCOMP] Semantic language profile: " << report.profile.name
              << " [" << report.profile.id << "]\n"
              << "  Paradigm: " << report.profile.paradigm << "\n"
              << "  Type system: " << report.profile.type_system << "\n"
              << "  Memory model: " << report.profile.memory_model << "\n"
              << "  Execution model: " << report.profile.execution_model << "\n"
              << "  Capability categories:";
    for (const auto& category : report.capability_categories) std::cout << " " << category;
    std::cout << "\n  Semantic feature records: " << report.semantic_features.size() << "\n";
    for (const auto& diagnostic : report.diagnostics) std::cout << "  Note: " << diagnostic << '\n';
    return 0;
}

int compare_languages(const std::string& left, const std::string& right) {
    const auto report = research::SemanticLanguageEngine{}.compare(left, right);
    if (!report.recognized) {
        for (const auto& diagnostic : report.diagnostics) std::cerr << "[NEXCOMP] " << diagnostic << '\n';
        return 2;
    }
    std::cout << "[NEXCOMP] Language comparison: " << report.left.name
              << " vs " << report.right.name << "\n"
              << "  Differing dimensions: " << report.differing_dimensions
              << "/" << report.dimensions.size() << "\n";
    for (const auto& dimension : report.dimensions) {
        std::cout << "\n[" << research::language_dimension_name(dimension.dimension) << "]"
                  << (dimension.materially_different ? " DIFFERENT" : " MATCH") << "\n"
                  << "  " << report.left.name << ": " << dimension.left_summary << "\n"
                  << "  " << report.right.name << ": " << dimension.right_summary << "\n"
                  << "  " << dimension.interpretation << '\n';
    }
    std::cout << "\nShared construct categories: ";
    for (const auto& value : report.shared_construct_categories) std::cout << value << " ";
    std::cout << "\n" << report.left.name << " only: ";
    for (const auto& value : report.left_only_construct_categories) std::cout << value << " ";
    std::cout << "\n" << report.right.name << " only: ";
    for (const auto& value : report.right_only_construct_categories) std::cout << value << " ";
    std::cout << '\n';
    for (const auto& diagnostic : report.diagnostics) std::cout << "Note: " << diagnostic << '\n';
    return 0;
}


int memory_command(const std::string& command_line) {
    std::istringstream input(command_line);
    std::string action;
    input >> action;
    PersistentMemory memory(db_path() + ".memory.db");
    if (action == "add") {
        std::string kind, key, content;
        input >> kind >> key;
        std::getline(input >> std::ws, content);
        if (kind.empty() || key.empty() || content.empty()) {
            std::cout << "Usage: memory add <kind> <key> <content>\n";
            return 2;
        }
        std::cout << (memory.remember(kind, key, content) ? "Memory stored.\n" : "Memory unchanged; duplicate skipped.\n");
        return 0;
    }
    if (action == "search") {
        std::string query;
        std::getline(input >> std::ws, query);
        if (query.empty()) { std::cout << "Usage: memory search <query>\n"; return 2; }
        const auto entries = memory.recall(query);
        for (const auto& entry : entries)
            std::cout << "[" << entry.kind << "] " << entry.key << " v" << entry.version
                      << " confidence=" << entry.confidence << "\n  " << entry.content
                      << (entry.source.empty() ? "" : "\n  Source: " + entry.source) << "\n";
        std::cout << "Matches: " << entries.size() << '\n';
        return 0;
    }
    if (action == "context") {
        std::string query;
        std::getline(input >> std::ws, query);
        if (query.empty()) { std::cout << "Usage: memory context <query>\n"; return 2; }
        const auto context = KnowledgeRetriever{}.retrieve(memory, query);
        std::cout << "[NEXCOMP] Context retrieval: " << context.memories.size()
                  << " memories from " << context.candidates_examined << " lexical candidates"
                  << " | bytes=" << context.context_bytes
                  << (context.truncated ? " | truncated" : "") << "\n";
        for (const auto& item : context.memories) {
            std::cout << "\n[" << item.entry.kind << "] " << item.entry.key
                      << " | relevance=" << item.relevance
                      << " | confidence=" << item.entry.confidence;
            if (item.expanded_from_link)
                std::cout << " | via " << item.linked_from << " (" << item.relation << ")";
            std::cout << "\n" << item.entry.content;
            if (!item.entry.source.empty()) std::cout << "\nSource: " << item.entry.source;
            std::cout << '\n';
        }
        for (const auto& diagnostic : context.diagnostics)
            std::cout << "Note: " << diagnostic << '\n';
        return 0;
    }
    if (action == "graph") {
        const auto report = KnowledgeGraphAnalyzer{}.analyze(memory);
        std::cout << "[NEXCOMP] Knowledge graph: " << report.nodes_examined << " nodes, "
                  << report.edges_examined << " edges, " << report.connected_components
                  << " components, " << report.isolated_nodes << " isolated, "
                  << report.cycle_back_edges << " cycle back-edges"
                  << (report.truncated ? " | truncated" : "") << "\n";
        std::cout << "Relationship types:\n";
        for (const auto& item : report.relation_counts)
            std::cout << "  " << item.first << ": " << item.second << "\n";
        std::cout << "Central nodes:\n";
        for (const auto& node : report.hotspots)
            std::cout << "  [" << node.memory.kind << "] " << node.memory.key
                      << " | in=" << node.incoming << " out=" << node.outgoing
                      << " degree=" << node.degree << " centrality=" << node.centrality << "\n";
        for (const auto& diagnostic : report.diagnostics)
            std::cout << "Note: " << diagnostic << "\n";
        return 0;
    }
    if (action == "path") {
        std::string from, to;
        input >> from >> to;
        if (from.empty() || to.empty()) {
            std::cout << "Usage: memory path <from-key> <to-key>\\n";
            return 2;
        }
        const auto report = KnowledgeGraphIntelligence{}.shortest_path(memory, from, to);
        if (!report.found) {
            std::cout << "No path found between " << from << " and " << to << ".\\n";
            for (const auto& note : report.diagnostics) std::cout << "Note: " << note << "\\n";
            return 1;
        }
        std::cout << "[NEXCOMP] Shortest relationship path (" << report.path.size() << " nodes):\\n";
        for (std::size_t i = 0; i < report.path.size(); ++i) {
            const auto& node = report.path[i];
            std::cout << "  " << (i + 1) << ". [" << node.kind << "] " << node.key
                      << " v" << node.version << " confidence=" << node.confidence << "\\n"
                      << "     " << node.content << "\\n";
        }
        return 0;
    }
    if (action == "communities") {
        const auto report = KnowledgeGraphIntelligence{}.communities(memory);
        std::cout << "[NEXCOMP] Knowledge communities: " << report.communities.size()
                  << " groups, " << report.nodes_examined << " nodes, "
                  << report.edges_examined << " edges"
                  << (report.truncated ? " | truncated" : "") << "\\n";
        for (std::size_t i = 0; i < report.communities.size(); ++i) {
            const auto& group = report.communities[i];
            std::cout << "\\nGroup " << (i + 1) << " (" << group.members.size()
                      << " nodes, " << group.internal_edges << " relationships):\\n";
            for (const auto& node : group.members)
                std::cout << "  [" << node.kind << "] " << node.key
                          << " v" << node.version << " confidence=" << node.confidence << "\\n";
        }
        for (const auto& note : report.diagnostics) std::cout << "Note: " << note << "\\n";
        return 0;
    }
    if (action == "list") {
        const auto entries = memory.list();
        for (const auto& entry : entries)
            std::cout << "[" << entry.kind << "] " << entry.key << " v" << entry.version
                      << " confidence=" << entry.confidence << "\n  " << entry.content << "\n";
        std::cout << "Memories: " << entries.size() << '\n';
        return 0;
    }
    if (action == "relate") {
        std::string from, relation, to;
        input >> from >> relation >> to;
        if (from.empty() || relation.empty() || to.empty()) {
            std::cout << "Usage: memory relate <from-key> <relation> <to-key>\n";
            return 2;
        }
        std::cout << (memory.relate(from, relation, to) ? "Relation stored.\n" :
                      "Relation already exists or a key was not found.\n");
        return 0;
    }
    if (action == "stats") {
        const auto [count, bytes] = memory.stats();
        std::cout << "Persistent memory: " << count << " entries, " << bytes << " content bytes\n";
        return 0;
    }
    std::cout << "Usage: memory add <kind> <key> <content> | search <query> | context <query> | graph | path <from> <to> | communities | list | relate <from> <relation> <to> | stats\n";
    return 2;
}

void print_toolchains(const std::filesystem::path& root = {}) {
    const auto report = msvc::scan_local_toolchains(root);
    std::cout << "Visual Studio roots: " << report.visual_studio_roots.size()
              << "\nMSVC toolsets: " << report.toolsets.size() << '\n';
    for (const auto& toolset : report.toolsets) {
        std::cout << "\n[MSVC " << toolset.toolset_version << "] "
                  << toolset.root.string() << '\n';
        if (toolset.tools.empty()) std::cout << "  No compiler/linker binaries found\n";
        for (const auto& tool : toolset.tools) {
            std::cout << "  " << tool.name << " | host=" << tool.host_arch
                      << " target=" << tool.target_arch << " | " << tool.path.string();
            if (!tool.version.file.empty()) std::cout << " | file " << tool.version.file;
            std::cout << '\n';
        }
    }
    if (!report.windows_sdk_versions.empty()) {
        std::cout << "\nWindows SDK versions:\n";
        for (const auto& sdk : report.windows_sdk_versions)
            std::cout << "  " << sdk.filename().string() << " | " << sdk.string() << '\n';
    }
    for (const auto& diagnostic : report.diagnostics)
        std::cout << "[scan] " << diagnostic << '\n';
    std::cout << "\nStatic scan only: discovered executables were not launched.\n";
}
void print_stats(const KnowledgeBase& db) {
    const auto [count, bytes] = db.stats();
    std::cout << "Documents: " << count << "\nStored text: " << bytes << " bytes\n";
}
void console_help() {
    std::cout
        << "Console commands:\n"
        << "  research msvc         Run the MSVC research workflow\n"
        << "  learn msvc            Alias for research msvc\n"
        << "  research web <url>    Crawl a bounded same-origin site\n"
        << "  research plan <goal>  Build and persist an autonomous research plan\n"
        << "  research hypotheses <goal> Generate and rank testable hypotheses\n"
        << "  research experiments     List recorded experiment runs\n"
        << "  research intelligence [goal] Synthesize findings and evidence patterns\n"
        << "  discover <topic>      Discover official documentation and GitHub repositories\n"
        << "  analyze-repo <owner/name>  Analyze a public GitHub repository\n"
        << "  research discover <topic>  Discover and crawl candidate sources\n"
        << "  extract               Extract and validate indexed knowledge\n"
        << "  ask <question>       Ask the reasoning core\n"
        << "  study <url>          Fetch and index a public page\n"
        << "  languages            List language profiles\n"
        << "  study-language <name> Acquire official language documentation\n"
        << "  learn-language <name> Extract and version validated language facts\n"
        << "  sources              List stored sources\n"
        << "  memory <add|search|context|graph|list|relate|stats> Manage persistent memory\n"
        << "  stats                Show knowledge base statistics\n"
        << "  compat <obj> <lib> <linker> [--ltcg]\n"
        << "  toolchains [vs-root] Scan local MSVC toolchains\n"
        << "  clear                Clear the console\n"
        << "  exit                 Close NEXCOMP\n"
        << "Natural-language triggers: изучи MSVC, study MSVC, research MSVC.\n";
}
int plan_research(KnowledgeBase& db, const std::string& objective);
int generate_hypotheses(KnowledgeBase& db, const std::string& objective);
int list_experiments();
int analyze_research_intelligence(const std::string& objective);
int run_autonomous_runtime(const std::string& objective) {
    PersistentMemory memory(db_path() + ".memory.db");
    AutonomousRuntimeOptions options;
    options.objective = objective;
    const auto report = AutonomousRuntimeEngine(memory).run(options);
    std::cout << "[NEXCOMP] Autonomous runtime cycle"
              << "\n  Cycle: " << report.cycle_id
              << "\n  Objective: " << report.objective
              << "\n  Memories examined: " << report.memories_examined
              << " | low confidence: " << report.low_confidence_records
              << "\n  Planned tasks: " << report.planned_tasks
              << " | improvement proposals: " << report.improvement_candidates
              << "\n  Hypotheses: " << report.hypotheses_examined
              << " | experiment runs: " << report.experiment_runs
              << " | research patterns: " << report.research_insights
              << "\n  Truncated: " << (report.truncated ? "yes" : "no")
              << " | persisted: " << (report.persisted ? "yes" : "no") << '\n';
    for (const auto& phase : report.phases)
        std::cout << "  [" << to_string(phase.status) << "] "
                  << phase.name << ": " << phase.summary << '\n';
    if (!report.next_actions.empty()) {
        std::cout << "\nNext actions:\n";
        for (std::size_t i = 0; i < report.next_actions.size(); ++i)
            std::cout << "  " << (i + 1) << ". " << report.next_actions[i] << '\n';
    }
    for (const auto& diagnostic : report.diagnostics)
        std::cout << "Diagnostic: " << diagnostic << '\n';
    std::cout << "\nSafety: this cycle does not execute planned tasks or modify source/model artifacts.\n";
    return report.phases.empty() ? 1 : 0;
}

int run_autonomous_runtime(const std::string& objective);
int run_autonomous_planning(const std::string& objective, const std::string& previous_plan = {});

int run_console(KnowledgeBase& db) {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::cout << "NEXCOMP 0.3.0 | Native C++ console\n"
              << "MSVC research workflow + evidence-grounded retrieval | type 'help'\n";
    std::string line;
    while (std::cout << "\nnexcomp> " && std::getline(std::cin, line)) {
        if (line.empty()) continue;
        std::istringstream input(line);
        std::string command;
        input >> command;
        std::string rest;
        std::getline(input >> std::ws, rest);
        try {
            if (command == "exit" || command == "quit") return 0;
            if (command == "help") console_help();
            else if (command == "clear") {
#ifdef _WIN32
                std::system("cls");
#else
                std::system("clear");
#endif
            } else if (command == "research" || command == "learn") {
                if (rest == "experiments") { (void)list_experiments();
                } else if (rest == "intelligence" || rest.rfind("intelligence ", 0) == 0) {
                    const auto objective = rest.size() > 13 ? rest.substr(13) : std::string("all research");
                    (void)analyze_research_intelligence(objective);
                } else if (rest == "hypotheses" || rest.rfind("hypotheses ", 0) == 0) {
                    const auto objective = rest.size() > 10 ? rest.substr(11) : std::string{};
                    if (objective.empty()) std::cout << "Usage: research hypotheses <objective>\n";
                    else (void)generate_hypotheses(db, objective);
                } else if (rest == "plan" || rest.rfind("plan ", 0) == 0) {
                    const auto objective = rest.substr(5);
                    if (objective.empty()) std::cout << "Usage: research plan <objective>\n";
                    else (void)plan_research(db, objective);
                } else if (rest.rfind("discover ", 0) == 0) {
                    const auto topic = rest.substr(9);
                    if (topic.empty()) std::cout << "Usage: research discover <topic>\n";
                    else (void)discover_sources(db, topic, true);
                } else if (rest.rfind("web ", 0) == 0) {
                    const auto seed = rest.substr(4);
                    if (seed.empty()) std::cout << "Usage: research web <seed-url>\n";
                    else (void)research_web(db, seed);
                } else if (rest.empty()) std::cout << "Usage: research msvc | research web <seed-url>\n";
                else (void)research_topic(db, rest);
            } else if (command == "analyze-repo") {
                if (rest.empty()) std::cout << "Usage: analyze-repo <owner/name>\n";
                else (void)analyze_repository(rest);
            } else if (command == "discover") {
                if (rest.empty()) std::cout << "Usage: discover <topic>\n";
                else (void)discover_sources(db, rest, false);
            } else if (command == "autonomous") {
                (void)run_autonomous_runtime(rest);
            } else if (command == "autoplan") {
                if (rest.rfind("--replan ", 0) == 0)
                    (void)run_autonomous_planning({}, rest.substr(9));
                else
                    (void)run_autonomous_planning(rest);
            } else if (command == "memory") {
                (void)memory_command(rest);
            } else if (command == "extract") {
                (void)extract_knowledge(db);
            } else if (command == "languages") {
                print_languages();
            } else if (command == "study-language") {
                if (rest.empty()) std::cout << "Usage: study-language <name>\n";
                else (void)study_language(db, rest);
            } else if (command == "learn-language") {
                if (rest.empty()) std::cout << "Usage: learn-language <name>\n";
                else (void)learn_language(db, rest);
            } else if (command == "study") {
                if (rest.empty()) std::cout << "Usage: study <url>\n";
                else study_url(db, rest);
            } else if (command == "ask") {
                if (rest.empty()) std::cout << "Usage: ask <question>\n";
                else ask_question(db, rest);
            } else if (command == "sources") {
                for (const auto& doc : db.list())
                    std::cout << "#" << doc.id << " " << doc.title << "\n  " << doc.url << '\n';
            } else if (command == "stats") print_stats(db);
            else if (command == "toolchains") {
                print_toolchains(rest.empty() ? std::filesystem::path{} : std::filesystem::path(rest));
            } else if (command == "compat") {
                std::istringstream args(rest);
                std::string obj, lib, linker, flag;
                args >> obj >> lib >> linker >> flag;
                if (obj.empty() || lib.empty() || linker.empty()) {
                    std::cout << "Usage: compat <obj> <lib> <linker> [--ltcg]\n";
                } else {
                    const auto report = msvc::compatibility_report(obj, lib, linker, flag == "--ltcg");
                    std::cout << report << '\n';
                }
            } else {
                std::string lowered = line;
                for (char& ch : lowered)
                    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
                if (lowered.find("изучи msvc") != std::string::npos ||
                    lowered.find("study msvc") != std::string::npos ||
                    lowered.find("research msvc") != std::string::npos ||
                    lowered.find("learn msvc") != std::string::npos) {
                    (void)research_topic(db, "msvc");
                } else {
                    ask_question(db, line);
                }
            }
        } catch (const std::exception& error) {
            std::cerr << "[NEXCOMP] Error: " << error.what() << '\n';
        }
    }
    return 0;
}

int plan_research(KnowledgeBase& db, const std::string& objective) {
    PersistentMemory memory(db_path() + ".memory.db");
    const auto report = research::AutonomousResearchPlanner(db, memory).plan(objective);
    std::cout << "[NEXCOMP] Autonomous research plan"
              << "\n  Objective: " << report.objective
              << "\n  Plan key: " << report.plan_key
              << "\n  Persistent-memory matches: " << report.memory_matches
              << "\n  Indexed documents: " << report.indexed_documents
              << "\n  Candidate sources: " << report.candidate_sources.size()
              << "\n  Persisted: " << (report.persisted ? "yes" : "no") << "\n";
    if (!report.knowledge_gaps.empty()) {
        std::cout << "\nKnowledge gaps:\n";
        for (const auto& gap : report.knowledge_gaps) std::cout << "  - " << gap << '\n';
    }
    if (!report.candidate_sources.empty()) {
        std::cout << "\nCandidate sources:\n";
        for (const auto& source : report.candidate_sources)
            std::cout << "  [" << source.trust << "] " << source.title
                      << "\n    " << source.url << '\n';
    }
    std::cout << "\nExecution plan:\n";
    for (const auto& step : report.steps) {
        std::cout << "  " << step.id << ". [" << research::to_string(step.action)
                  << "] " << step.title << " | priority=" << step.priority;
        if (step.requires_external_access) std::cout << " | external";
        if (!step.dependencies.empty()) {
            std::cout << " | depends:";
            for (const auto dependency : step.dependencies) std::cout << " " << dependency;
        }
        std::cout << "\n     " << step.rationale
                  << "\n     Query: " << step.query << '\n';
    }
    for (const auto& diagnostic : report.diagnostics)
        std::cout << "Note: " << diagnostic << '\n';
    return report.steps.empty() ? 1 : 0;
}


int generate_hypotheses(KnowledgeBase& db, const std::string& objective) {
    PersistentMemory memory(db_path() + ".memory.db");
    const auto plan = research::AutonomousResearchPlanner(db, memory).plan(objective);
    const auto hypotheses = research::HypothesisEngine(memory).generate(plan);
    std::cout << "[NEXCOMP] Hypothesis Engine"
              << "\n  Objective: " << plan.objective
              << "\n  Generated: " << hypotheses.size()
              << "\n  Evidence status: provisional until evidence is recorded\n";
    for (std::size_t i = 0; i < hypotheses.size(); ++i) {
        const auto& item = hypotheses[i];
        std::cout << "\n  " << (i + 1) << ". [" << research::to_string(item.status)
                  << "] priority=" << item.priority
                  << "\n     " << item.statement
                  << "\n     Test: " << item.test_method
                  << "\n     Expected: " << item.expected_observation
                  << "\n     ID: " << item.id << '\n';
    }
    return hypotheses.empty() ? 1 : 0;
}

int run_autonomous_planning(const std::string& objective,
                            const std::string& previous_plan) {
    PersistentMemory memory(db_path() + ".memory.db");
    AutonomousPlanningOptions options;
    options.objective = objective;
    const auto engine = AutonomousPlanningEngine(memory);
    const auto report = previous_plan.empty()
        ? engine.plan(options) : engine.replan(previous_plan, options);
    std::cout << "[NEXCOMP] Autonomous planning report"
              << "\n  Objective: " << report.objective
              << "\n  Plan key: " << report.plan_key
              << "\n  Previous plan: " << (report.previous_plan_key.empty() ? "none" : report.previous_plan_key)
              << "\n  Memories examined: " << report.memories_examined
              << "\n  Hypotheses: " << report.hypotheses
              << " | experiment runs: " << report.experiment_runs
              << " | research insights: " << report.research_insights
              << "\n  Low-confidence records: " << report.low_confidence_records
              << "\n  Tasks: " << report.tasks.size()
              << " | truncated: " << (report.truncated ? "yes" : "no")
              << " | persisted: " << (report.persisted ? "yes" : "no") << '\n';
    for (const auto& task : report.tasks) {
        std::cout << "\n  " << task.id << ". [" << to_string(task.action)
                  << "] " << task.title
                  << " | priority=" << task.priority;
        if (task.requires_external_access) std::cout << " | external";
        if (!task.dependencies.empty()) {
            std::cout << " | depends:";
            for (const auto dependency : task.dependencies) std::cout << " " << dependency;
        }
        std::cout << "\n     " << task.rationale << '\n';
    }
    for (const auto& diagnostic : report.diagnostics)
        std::cout << "Note: " << diagnostic << '\n';
    return report.tasks.empty() ? 1 : 0;
}

int run_self_improvement(const std::string& objective) {
    PersistentMemory memory(db_path() + ".memory.db");
    const auto report = SelfImprovementEngine(memory).inspect(objective);
    std::cout << "[NEXCOMP] Self-improvement report"
              << "\n  Objective: " << report.objective
              << "\n  Memories examined: " << report.memories_examined
              << "\n  Low-confidence records: " << report.low_confidence_records
              << "\n  Hypotheses: " << report.hypotheses
              << " | experiment runs: " << report.experiment_runs
              << "\n  Candidates: " << report.candidates.size()
              << " | truncated: " << (report.truncated ? "yes" : "no")
              << " | persisted: " << (report.persisted ? "yes" : "no") << '\n';
    for (const auto& item : report.candidates) {
        std::cout << "\n  [" << to_string(item.status) << "] " << item.capability
                  << " | priority=" << item.priority
                  << "\n     " << item.proposal
                  << "\n     " << item.rationale
                  << "\n     Candidate ID: " << item.id
                  << "\n     Evidence key required: " << item.evidence_key << '\n';
    }
    std::cout << "\nSafety: proposals are not applied automatically. "
              << "Measured evidence and explicit promotion are required.\n";
    for (const auto& safeguard : report.safeguards)
        std::cout << "  - " << safeguard << '\n';
    return report.candidates.empty() ? 1 : 0;
}

int run_self_monitoring() {
    PersistentMemory memory(db_path() + ".memory.db");
    const auto report = SelfMonitoringEngine(memory).inspect();
    std::cout << "[NEXCOMP] Self-monitoring report"
              << "\\n  Records examined: " << report.records_examined
              << "\\n  Links examined: " << report.links_examined
              << "\\n  Record kinds: " << report.records_by_kind
              << "\\n  Low-confidence records: " << report.low_confidence_records
              << "\\n  Empty records: " << report.empty_records
              << "\\n  Orphan links: " << report.orphan_links
              << "\\n  Research plan steps: " << report.research_plans
              << "\\n  Hypotheses: " << report.hypotheses
              << "\\n  Experiment runs: " << report.experiment_runs
              << "\\n  Research insights: " << report.research_insights
              << "\\n  Truncated: " << (report.truncated ? "yes" : "no")
              << "\\n  Persisted: " << (report.persisted ? "yes" : "no") << '\\n';
    for (const auto& finding : report.findings)
        std::cout << "[" << finding.severity << "] " << finding.code
                  << " (" << finding.count << "): " << finding.message << '\\n';
    for (const auto& item : report.recommendations)
        std::cout << "Next: " << item << '\\n';
    return 0;
}

int analyze_research_intelligence(const std::string& objective) {
    PersistentMemory memory(db_path() + ".memory.db");
    const auto report = research::ResearchIntelligence(memory).analyze(objective);
    std::cout << "[NEXCOMP] Research intelligence synthesis"
              << "\n  Objective: " << report.objective
              << "\n  Memories examined: " << report.memories_examined
              << "\n  Hypotheses: " << report.hypotheses_examined
              << " | supported=" << report.supported_hypotheses
              << " refuted=" << report.refuted_hypotheses
              << " inconclusive=" << report.inconclusive_hypotheses
              << " proposed=" << report.proposed_hypotheses
              << "\n  Evidence: " << report.evidence_examined
              << " | supports=" << report.supporting_evidence
              << " refutes=" << report.refuting_evidence
              << " neutral=" << report.neutral_evidence
              << "\n  Conflicting hypotheses: " << report.conflicting_hypotheses
              << "\n  Insight key: " << report.insight_key
              << "\n  Persisted: " << (report.persisted ? "yes" : "no") << '\\n';
    if (!report.recurring_patterns.empty()) {
        std::cout << "\\nRecurring evidence terms:\\n";
        for (const auto& pattern : report.recurring_patterns)
            std::cout << "  " << pattern.term << " (" << pattern.evidence_count << ")\\n";
    }
    for (const auto& item : report.recommendations)
        std::cout << "Next: " << item << '\\n';
    for (const auto& item : report.diagnostics)
        std::cout << "Note: " << item << '\\n';
    return 0;
}

int list_experiments() {
    PersistentMemory memory(db_path() + ".memory.db");
    const auto entries = memory.list(500);
    std::size_t count = 0;
    std::cout << "[NEXCOMP] Recorded experiment runs\n";
    for (const auto& entry : entries) {
        if (entry.kind != "experiment_run") continue;
        ++count;
        std::cout << "\n[" << entry.key << "] v" << entry.version
                  << "\n" << entry.content << '\n';
    }
    if (count == 0) std::cout << "No experiment runs have been recorded.\n";
    else std::cout << "\nRuns: " << count << '\n';
    return 0;
}

}
int run_cli(int argc, char** argv) {
    if (argc < 2) { help(); return 0; }
    const std::string command = argv[1];
    if (command == "--help" || command == "-h" || command == "help") { help(); return 0; }
    if (command == "--version" || command == "version") {
        std::cout << "NEXCOMP 0.3.0 (C++20)\n";
        return 0;
    }
    if (command == "toolchains") {
        print_toolchains(argc > 2 ? std::filesystem::path(argv[2]) : std::filesystem::path{});
        return 0;
    }
    if (command == "compat") {
        if (argc < 5) {
            std::cerr << "Usage: nexcomp compat <object-toolset> <library-toolset> <linker-toolset> [--ltcg]\n";
            return 2;
        }
        const bool ltcg = argc > 5 && std::string(argv[5]) == "--ltcg";
        const auto report = msvc::compatibility_report(argv[2], argv[3], argv[4], ltcg);
        std::cout << report << '\n';
        return report.find("Unknown toolset") == std::string::npos &&
               report.find("requirement: FAIL") == std::string::npos ? 0 : 1;
    }
    try {
        KnowledgeBase db(db_path());
        if (command == "console" || command == "shell") return run_console(db);
        if (command == "self-monitor") return run_self_monitoring();
        if (command == "improve") {
            std::string objective;
            for (int i = 2; i < argc; ++i) {
                if (!objective.empty()) objective += ' ';
                objective += argv[i];
            }
            return run_self_improvement(objective);
        }
        if (command == "autonomous") {
            std::string objective;
            for (int i = 2; i < argc; ++i) {
                if (!objective.empty()) objective += ' ';
                objective += argv[i];
            }
            return run_autonomous_runtime(objective);
        }
        if (command == "autoplan") {
            if (argc >= 4 && std::string(argv[2]) == "--replan")
                return run_autonomous_planning({}, argv[3]);
            std::string objective;
            for (int i = 2; i < argc; ++i) {
                if (!objective.empty()) objective += ' ';
                objective += argv[i];
            }
            return run_autonomous_planning(objective);
        }
        if (command == "research" || command == "learn") {
            if (argc == 3 && std::string(argv[2]) == "experiments")
                return list_experiments();
            if (argc >= 3 && std::string(argv[2]) == "intelligence") {
                std::string objective = "all research";
                if (argc >= 4) {
                    objective.clear();
                    for (int i = 3; i < argc; ++i) {
                        if (!objective.empty()) objective += ' ';
                        objective += argv[i];
                    }
                }
                return analyze_research_intelligence(objective);
            }
            if (argc >= 3 && std::string(argv[2]) == "hypotheses") {
                if (argc < 4) { std::cerr << "Usage: nexcomp research hypotheses <objective>\n"; return 2; }
                std::string objective;
                for (int i = 3; i < argc; ++i) { if (!objective.empty()) objective += ' '; objective += argv[i]; }
                return generate_hypotheses(db, objective);
            }
            if (argc >= 3 && std::string(argv[2]) == "plan") {
                if (argc < 4) { std::cerr << "Usage: nexcomp research plan <objective>\n"; return 2; }
                std::string objective;
                for (int i = 3; i < argc; ++i) {
                    if (!objective.empty()) objective += ' ';
                    objective += argv[i];
                }
                return plan_research(db, objective);
            }
            if (argc >= 4 && std::string(argv[2]) == "web")
                return research_web(db, argv[3]);
            if (argc >= 4 && std::string(argv[2]) == "discover") {
                std::string topic;
                for (int i = 3; i < argc; ++i) { if (!topic.empty()) topic += ' '; topic += argv[i]; }
                return discover_sources(db, topic, true);
            }
            if (argc < 3) { std::cerr << "Usage: nexcomp research msvc | research web <seed-url>\n"; return 2; }
            return research_topic(db, argv[2]);
        }
        if (command == "discover") {
            if (argc < 3) { std::cerr << "Usage: nexcomp discover <topic>\n"; return 2; }
            std::string topic;
            for (int i = 2; i < argc; ++i) { if (!topic.empty()) topic += ' '; topic += argv[i]; }
            return discover_sources(db, topic, false);
        }
        if (command == "analyze-repo") {
            if (argc < 3) { std::cerr << "Usage: nexcomp analyze-repo <owner/name>\n"; return 2; }
            return analyze_repository(argv[2]);
        }
        if (command == "languages") { print_languages(); return 0; }
        if (command == "study-language") {
            if (argc < 3) { std::cerr << "Usage: nexcomp study-language <name>\n"; return 2; }
            std::string name;
            for (int i = 2; i < argc; ++i) { if (!name.empty()) name += ' '; name += argv[i]; }
            return study_language(db, name);
        }
        if (command == "learn-language") {
            if (argc < 3) { std::cerr << "Usage: nexcomp learn-language <name>\n"; return 2; }
            std::string name;
            for (int i = 2; i < argc; ++i) { if (!name.empty()) name += ' '; name += argv[i]; }
            return learn_language(db, name);
        }
        if (command == "analyze-language") {
            if (argc < 3) { std::cerr << "Usage: nexcomp analyze-language <name>\n"; return 2; }
            std::string name;
            for (int i = 2; i < argc; ++i) { if (!name.empty()) name += ' '; name += argv[i]; }
            return analyze_language(name);
        }
        if (command == "compare-languages") {
            if (argc != 4) { std::cerr << "Usage: nexcomp compare-languages <language-A> <language-B>\n"; return 2; }
            return compare_languages(argv[2], argv[3]);
        }
        if (command == "memory") {
            std::string args;
            for (int i = 2; i < argc; ++i) { if (!args.empty()) args += " "; args += argv[i]; }
            return memory_command(args);
        }
        if (command == "extract") return extract_knowledge(db);
        if (command == "study") {
            if (argc < 3) { std::cerr << "Usage: nexcomp study <url>\n"; return 2; }
            study_url(db, argv[2]);
            return 0;
        }
        if (command == "ask") {
            if (argc < 3) { std::cerr << "Usage: nexcomp ask <query>\n"; return 2; }
            std::string query;
            for (int i = 2; i < argc; ++i) { if (!query.empty()) query += ' '; query += argv[i]; }
            ask_question(db, query);
            return 0;
        }
        if (command == "sources") {
            for (const auto& doc : db.list())
                std::cout << "#" << doc.id << " " << doc.title << "\n  " << doc.url << '\n';
            return 0;
        }
        if (command == "stats") { print_stats(db); return 0; }
        help();
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "[NEXCOMP] Error: " << error.what() << '\n';
        return 1;
    }
}
}
