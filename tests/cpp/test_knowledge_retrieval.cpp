#include "nexcomp/core/knowledge_retrieval.hpp"

#include <cassert>
#include <filesystem>
#include <string>
#include <vector>

int main() {
    using namespace nexcomp;
    const auto root = std::filesystem::temp_directory_path() / "nexcomp-knowledge-retrieval-tests";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    {
        PersistentMemory memory((root / "memory.db").string());
        memory.remember("concept", "cpp_raii",
            "RAII manages resource lifetime through deterministic object destruction in C++.",
            0.98, "https://isocpp.org");
        memory.remember("concept", "rust_ownership",
            "Rust ownership and borrowing enforce memory safety without a garbage collector.",
            0.95, "https://doc.rust-lang.org");
        memory.remember("note", "unrelated_music",
            "Audio playlists and music metadata are stored separately.", 0.99, "local");
        memory.remember("detail", "cpp_destructor",
            "A destructor releases an owned resource when the object lifetime ends.",
            0.90, "https://en.cppreference.com");
        memory.relate("cpp_raii", "explained_by", "cpp_destructor");

        KnowledgeRetriever retriever;
        const auto result = retriever.retrieve(memory, "C++ RAII resource lifetime");
        assert(!result.memories.empty());
        assert(result.memories.front().entry.key == "cpp_raii");
        assert(result.candidates_examined >= 1);
        bool linked = false;
        for (const auto& item : result.memories)
            if (item.entry.key == "cpp_destructor" && item.expanded_from_link) linked = true;
        assert(linked);
        assert(result.context_bytes > 0);

        KnowledgeRetrievalOptions limited;
        limited.max_results = 1;
        limited.max_context_bytes = 4096;
        const auto capped = retriever.retrieve(memory, "C++ RAII resource lifetime", limited);
        assert(capped.memories.size() == 1);
        assert(capped.truncated);

        const auto prior = retriever.retrieve(memory, "destructor cleanup",
            KnowledgeRetrievalOptions{}, {"cpp_raii"});
        assert(!prior.memories.empty());

        const auto empty = retriever.retrieve(memory, "!?");
        assert(empty.memories.empty());
        assert(!empty.diagnostics.empty());
    }
    std::filesystem::remove_all(root);
    return 0;
}
