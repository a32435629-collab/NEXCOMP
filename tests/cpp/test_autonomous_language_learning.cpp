#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/research/autonomous_language_learning.hpp"

#include <cassert>
#include <filesystem>
#include <string>

int main() {
    using namespace nexcomp;
    using namespace nexcomp::research;
    const auto root = std::filesystem::temp_directory_path() / "nexcomp-language-learning-tests";
    std::filesystem::create_directories(root);
    const auto db_path = (root / "knowledge.db").string();
    const auto versions_path = (root / "versions.db").string();
    std::filesystem::remove(db_path);
    std::filesystem::remove(versions_path);

    {
        KnowledgeBase db(db_path);
        const std::string claim =
            "Rust ownership is a memory management system that guarantees memory safety without garbage collection.";
        assert(db.save("https://a.doc.rust-lang.org/rust", "Rust memory model", claim + " Additional documentation text that is sufficiently long for indexing and provides a detailed explanation of the language memory model and its guarantees."));
        assert(db.save("https://b.doc.rust-lang.org/rust", "Rust ownership", claim + " More documentation text that is sufficiently long for indexing and provides a detailed explanation of ownership and borrowing semantics in the language."));
        assert(db.save("https://c.doc.rust-lang.org/rust", "Rust syntax",
            "Rust syntax defines expressions and statements using a grammar that describes valid source code. This documentation text is long enough to be indexed and describes the syntax rules in additional detail for the language learner."));
        const auto first = AutonomousLanguageLearningEngine{}.learn(db, "rust", versions_path);
        assert(first.documents_examined == 3);
        assert(first.candidate_facts >= 2);
        assert(first.corroborated_facts >= 1);
        assert(first.unverified_facts >= 1);
        assert(!first.facts.empty());
        for (const auto& fact : first.facts) {
            assert(fact.language_id == "rust");
            assert(fact.version == 1);
        }
        const auto second = AutonomousLanguageLearningEngine{}.learn(db, "rust", versions_path);
        assert(second.new_versions == first.new_versions);
        for (const auto& fact : second.facts) assert(fact.version == 2);
    }

    std::filesystem::remove_all(root);
    return 0;
}
