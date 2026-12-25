#include "nexcomp/core/persistent_memory.hpp"

#include <cassert>
#include <filesystem>
#include <stdexcept>
#include <string>

int main() {
    using namespace nexcomp;
    const auto root = std::filesystem::temp_directory_path() / "nexcomp-persistent-memory-tests";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    const auto path = (root / "memory.db").string();

    {
        PersistentMemory memory(path);
        assert(memory.remember("concept", "cpp_raii",
            "RAII ties resource lifetime to object lifetime in C++.", 0.95, "https://en.cppreference.com/"));
        assert(!memory.remember("concept", "cpp_raii",
            "RAII ties resource lifetime to object lifetime in C++.", 0.95, "https://en.cppreference.com/"));
        assert(memory.remember("concept", "cpp_raii",
            "RAII ties resource lifetime to object scope and deterministic cleanup in C++.", 0.98,
            "https://isocpp.org/"));
        assert(memory.remember("concept", "cpp_raii",
            "RAII ties resource lifetime to object scope and deterministic cleanup in C++.", 0.98,
            "https://isocpp.org/updated"));

        assert(memory.remember("language", "cpp", "C++ is a compiled general-purpose programming language."));
        assert(memory.remember("language", "rust", "Rust is a systems programming language."));
        assert(memory.remember("language", "cpp20",
            "C++20 supports concepts, coroutines, modules and ranges."));
        assert(memory.remember("syntax", "quoted_text",
            "The parser accepts \\"quoted\\" identifiers and C++20 tokens."));
        assert(memory.relate("cpp", "compared_with", "rust"));
        assert(!memory.relate("cpp", "compared_with", "rust"));

        const auto found = memory.recall("RAII resource lifetime");
        assert(found.size() == 1);
        assert(found.front().key == "cpp_raii");
        assert(found.front().version == 3);
        assert(found.front().confidence > 0.97);
        assert(found.front().source == "https://isocpp.org/updated");

        const auto cpp20 = memory.recall("C++20");
        assert(cpp20.size() == 2);
        assert(cpp20.front().key == "cpp20" || cpp20.back().key == "cpp20");
        const auto quoted = memory.recall("\\\"quoted\\\"");
        assert(quoted.size() == 1);
        assert(quoted.front().key == "quoted_text");
        const auto operator_text = memory.recall("C++20 OR Rust");
        assert(operator_text.empty());

        const auto links = memory.related("cpp");
        assert(links.size() == 1);
        assert(links.front().relation == "compared_with");
        assert(links.front().to_key == "rust");

        const auto all = memory.list();
        assert(all.size() == 5);
        const auto stats = memory.stats();
        assert(stats.first == 5);
        assert(stats.second > 0);

        bool rejected = false;
        try { (void)memory.remember("fact", "bad", "invalid confidence", 1.5); }
        catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }

    {
        PersistentMemory reopened(path);
        const auto found = reopened.recall("deterministic cleanup");
        assert(found.size() == 1);
        assert(found.front().version == 2);
    }

    std::filesystem::remove_all(root);
    return 0;
}
