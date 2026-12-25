#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/research/web_research.hpp"

#include <cassert>
#include <filesystem>
#include <string>
#include <unordered_map>

using namespace nexcomp;
using namespace nexcomp::research;

int main() {
    const auto path = std::filesystem::temp_directory_path() / "nexcomp_web_research_test.db";
    std::error_code ec;
    std::filesystem::remove(path, ec);
    KnowledgeBase knowledge(path.string());

    const std::string root = R"(<html><head><title>Compiler overview</title></head><body>
      <p>Compiler architecture includes parsing, semantic analysis, optimization and code generation.
      A compiler translates source programs into executable representations using several stages.
      Each stage transforms structured input into a representation that later stages can inspect and validate.
      Compiler implementations commonly separate parsing, semantic checks, optimization and final code emission.</p>
      <a href="/guide">Guide</a><a href="https://outside.example/ignore">Outside</a>
    </body></html>)";
    const std::string guide = R"(<html><head><title>Compiler guide</title></head><body>
      <p>Semantic analysis validates types, scopes and declarations before intermediate representation
      generation. Optimization improves generated code while preserving program behavior.
      A compiler may apply data-flow analysis, constant propagation and dead-code elimination before emission.
      The resulting executable representation is then consumed by a linker or runtime environment.</p>
    </body></html>)";

    std::unordered_map<std::string, HttpResponse> pages{
        {"https://docs.example/robots.txt", {200, "text/plain", "User-agent: *\nDisallow: /private\n"}},
        {"https://docs.example/", {200, "text/html", root}},
        {"https://docs.example/guide", {200, "text/html", guide}},
        {"https://docs.example/private", {200, "text/html", guide}}
    };
    WebResearchEngine engine(knowledge, [&](const std::string& url) {
        const auto it = pages.find(url);
        if (it == pages.end()) return HttpResponse{404, "text/plain", {}};
        return it->second;
    });

    WebResearchOptions options;
    options.max_pages = 8;
    options.max_depth = 2;
    const auto report = engine.run({"https://docs.example/"}, options);
    assert(report.indexed == 2);
    assert(report.failed == 0);
    assert(report.items.size() == 2);
    assert(knowledge.stats().first == 2);

    const auto second = engine.run({"https://docs.example/private"}, options);
    assert(second.blocked == 1);
    assert(second.indexed == 0);

    std::filesystem::remove(path, ec);
    std::filesystem::remove(path.string() + "-wal", ec);
    std::filesystem::remove(path.string() + "-shm", ec);
    return 0;
}
