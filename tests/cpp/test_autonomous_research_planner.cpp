#include "nexcomp/research/autonomous_research_planner.hpp"

#include <cassert>
#include <filesystem>
#include <stdexcept>
#include <string>

int main() {
    using namespace nexcomp;
    using namespace nexcomp::research;

    const auto base = std::filesystem::temp_directory_path() /
        "nexcomp_autonomous_research_planner_test";
    const auto knowledge_path = base.string() + ".knowledge.db";
    const auto memory_path = base.string() + ".memory.db";
    std::error_code ignored;
    std::filesystem::remove(knowledge_path, ignored);
    std::filesystem::remove(memory_path, ignored);

    {
        KnowledgeBase knowledge(knowledge_path);
        PersistentMemory memory(memory_path);
        assert(knowledge.save("https://docs.example.test/compiler",
                              "Compiler architecture",
                              "A compiler translates source programs into target representations. Compiler architecture includes lexical analysis, parsing, semantic analysis, intermediate representation, optimization and code generation. Compiler implementations also validate inputs and report diagnostics for invalid programs."));
        assert(memory.remember("fact", "compiler.pipeline",
            "Compiler pipelines commonly include parsing, semantic analysis and code generation.",
            0.9, "https://docs.example.test/compiler"));

        const auto fetch = [](const std::string&) {
            HttpResponse response;
            response.status = 200;
            response.body = R"({"items":[{"full_name":"example/compiler-research","html_url":"https://github.com/example/compiler-research","description":"Compiler architecture and implementation","stargazers_count":42}]})";
            return response;
        };
        AutonomousResearchPlanner planner(knowledge, memory, fetch);
        ResearchPlanOptions options;
        options.max_sources = 4;
        options.max_memory_items = 5;
        const auto report = planner.plan("compiler", options);

        assert(report.objective == "compiler");
        assert(!report.plan_key.empty());
        assert(report.memory_matches >= 1);
        assert(report.indexed_documents >= 1);
        assert(!report.candidate_sources.empty());
        assert(report.steps.size() == 11);
        assert(report.persisted);
        assert(!report.knowledge_gaps.empty());
        for (std::size_t i = 0; i < report.steps.size(); ++i) {
            assert(report.steps[i].id == i + 1);
            if (i == 0) assert(report.steps[i].dependencies.empty());
            else {
                assert(report.steps[i].dependencies.size() == 1);
                assert(report.steps[i].dependencies.front() == i);
            }
        }
        const auto stored = memory.list(20);
        assert(stored.size() == report.steps.size() + 1);
        assert(memory.related(report.plan_key + "/step/2").size() == 2);
        assert(std::string(to_string(ResearchAction::ValidateEvidence)) == "validate_evidence");

        ResearchPlanOptions punctuation;
        punctuation.persist_plan = false;
        const auto punctuation_plan = planner.plan("C++ compiler", punctuation);
        assert(punctuation_plan.indexed_documents >= 1);
        assert(!punctuation_plan.steps.empty());

        ResearchPlanOptions bounded;
        bounded.max_steps = 3;
        bounded.persist_plan = false;
        const auto short_plan = planner.plan("compiler", bounded);
        assert(short_plan.steps.size() == 3);
        assert(short_plan.truncated);
        assert(!short_plan.persisted);

        bool rejected = false;
        try { (void)planner.plan("  "); }
        catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);

        rejected = false;
        try {
            ResearchPlanOptions invalid;
            invalid.max_steps = 0;
            (void)planner.plan("compiler", invalid);
        } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }

    std::filesystem::remove(knowledge_path, ignored);
    std::filesystem::remove(memory_path, ignored);
    std::filesystem::remove(knowledge_path + "-wal", ignored);
    std::filesystem::remove(knowledge_path + "-shm", ignored);
    std::filesystem::remove(memory_path + "-wal", ignored);
    std::filesystem::remove(memory_path + "-shm", ignored);
    return 0;
}
