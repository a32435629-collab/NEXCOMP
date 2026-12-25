#include "nexcomp/core/knowledge_graph.hpp"

#include <cassert>
#include <filesystem>

int main() {
    using namespace nexcomp;
    const auto root = std::filesystem::temp_directory_path() / "nexcomp-knowledge-graph-tests";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    {
        PersistentMemory memory((root / "memory.db").string());
        (void)memory.remember("concept", "compiler", "Compiler transforms source code.", 0.98, "docs");
        (void)memory.remember("concept", "lexer", "Lexer produces tokens.", 0.95, "docs");
        (void)memory.remember("concept", "parser", "Parser consumes tokens.", 0.94, "docs");
        (void)memory.remember("note", "isolated", "An unrelated stored note.", 0.7, "local");
        assert(memory.relate("compiler", "contains", "lexer"));
        assert(memory.relate("lexer", "feeds", "parser"));
        assert(memory.relate("parser", "references", "compiler"));
        assert(memory.all_links().size() == 3);

        const auto graph = KnowledgeGraphAnalyzer{}.analyze(memory);
        assert(graph.nodes_examined == 4);
        assert(graph.edges_examined == 3);
        assert(graph.connected_components == 2);
        assert(graph.isolated_nodes == 1);
        assert(graph.cyclic_components >= 1);
        assert(!graph.hotspots.empty());
        assert(graph.hotspots.front().degree == 2);
        assert(!graph.relation_counts.empty());
        assert(graph.relation_counts.front().second == 1);

        KnowledgeGraphOptions limited;
        limited.max_nodes = 2;
        const auto capped = KnowledgeGraphAnalyzer{}.analyze(memory, limited);
        assert(capped.nodes_examined == 2);
        assert(capped.truncated);
    }
    std::filesystem::remove_all(root);
    return 0;
}
