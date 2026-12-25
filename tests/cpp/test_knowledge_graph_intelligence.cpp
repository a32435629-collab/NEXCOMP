#include "nexcomp/core/knowledge_graph_intelligence.hpp"

#include <cassert>
#include <filesystem>

int main() {
    using namespace nexcomp;
    const auto root = std::filesystem::temp_directory_path() / "nexcomp-knowledge-graph-intelligence-tests";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    {
        PersistentMemory memory((root / "memory.db").string());
        (void)memory.remember("concept", "compiler", "Compiler transforms source code.");
        (void)memory.remember("concept", "lexer", "Lexer produces tokens.");
        (void)memory.remember("concept", "parser", "Parser consumes tokens.");
        (void)memory.remember("concept", "linker", "Linker combines object files.");
        (void)memory.remember("note", "isolated", "An unrelated note.");
        assert(memory.relate("compiler", "contains", "lexer"));
        assert(memory.relate("lexer", "feeds", "parser"));
        assert(memory.relate("linker", "uses", "compiler"));

        const auto path = KnowledgeGraphIntelligence{}.shortest_path(memory, "compiler", "parser");
        assert(path.found);
        assert(path.path.size() == 3);
        assert(path.path.front().key == "compiler");
        assert(path.path.back().key == "parser");

        const auto missing = KnowledgeGraphIntelligence{}.shortest_path(memory, "compiler", "unknown");
        assert(!missing.found);

        const auto groups = KnowledgeGraphIntelligence{}.communities(memory);
        assert(groups.communities.size() == 2);
        assert(groups.communities.front().members.size() == 3);
        assert(groups.communities.front().internal_edges == 2);
    }
    std::filesystem::remove_all(root);
    return 0;
}
