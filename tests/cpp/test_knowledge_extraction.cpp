#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/research/knowledge_extraction.hpp"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <string>

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = (std::filesystem::temp_directory_path() /
        ("nexcomp_extraction_" + std::to_string(stamp) + ".db")).string();

    {
        nexcomp::KnowledgeBase db(path);
        const std::string filler =
            " This technical reference explains implementation details for software developers. "
            "It describes supported environments and documents behavior with reproducible examples. "
            "The information is intended to help engineers understand the platform.";

        const std::string claim =
            "The compiler frontend is responsible for parsing source code and building syntax trees.";
        const std::string opposite =
            "The compiler frontend is not responsible for parsing source code and building syntax trees.";

        assert(db.save("https://learn.microsoft.com/en-us/cpp/compiler", "Compiler frontend",
                       claim + filler + "\n\x60\x60\x60cpp\nint main() { return 0; }\n\x60\x60\x60"));
        assert(db.save("https://docs.example.edu/compiler", "Compiler architecture",
                       claim + filler));
        assert(db.save("https://other.example.org/compiler", "Conflicting claim",
                       opposite + filler));
        assert(db.save("https://single.example.net/reference", "Single source",
                       "A linker combines object files and libraries into an executable image." + filler));

        const auto report = nexcomp::research::KnowledgeExtractionEngine(db).run();
        assert(!report.claims.empty());
        assert(report.contradicted >= 1);
        assert(report.unverified >= 1);
        assert(report.code_examples.size() == 1);
        assert(report.code_examples.front().source.url == "https://learn.microsoft.com/en-us/cpp/compiler");
        assert(!report.training_examples.empty());
        assert(report.training_examples.front().provenance.size() >= 2);
        for (const auto& claim_item : report.claims) {
            if (claim_item.text.find("compiler frontend") != std::string::npos) {
                assert(claim_item.status == nexcomp::research::ClaimStatus::Contradicted);
                assert(claim_item.evidence.size() == 3);
            }
        }
    }

    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::filesystem::remove(path + "-wal", ignored);
    std::filesystem::remove(path + "-shm", ignored);
    return 0;
}
