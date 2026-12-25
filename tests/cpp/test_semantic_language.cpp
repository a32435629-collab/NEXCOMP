#include "nexcomp/research/semantic_language.hpp"

#include <algorithm>
#include <cassert>
#include <string>

int main() {
    using namespace nexcomp::research;

    LanguageKnowledgeEngine knowledge;
    SemanticLanguageEngine engine(knowledge);

    const auto cpp = engine.analyze("C++");
    assert(cpp.recognized);
    assert(cpp.profile.id == "cpp");
    assert(!cpp.capability_categories.empty());
    assert(std::find(cpp.capability_categories.begin(), cpp.capability_categories.end(), "memory")
        != cpp.capability_categories.end());
    assert(!cpp.semantic_features.empty());

    const auto unknown = engine.analyze("unknown-language");
    assert(!unknown.recognized);
    assert(!unknown.diagnostics.empty());

    const auto comparison = engine.compare("Rust", "Go");
    assert(comparison.recognized);
    assert(comparison.left.id == "rust");
    assert(comparison.right.id == "go");
    assert(comparison.dimensions.size() == 5);
    assert(comparison.differing_dimensions >= 1);
    assert(!comparison.shared_construct_categories.empty());
    assert(std::find(comparison.left_only_construct_categories.begin(),
                     comparison.left_only_construct_categories.end(), "memory")
           != comparison.left_only_construct_categories.end());
    assert(std::find(comparison.right_only_construct_categories.begin(),
                     comparison.right_only_construct_categories.end(), "concurrency")
           != comparison.right_only_construct_categories.end());

    const auto same = engine.compare("C++", "cpp");
    assert(same.recognized);
    assert(same.differing_dimensions == 0);
    assert(same.shared_construct_categories.size() >= 5);

    const auto bad = engine.compare("C++", "not-a-language");
    assert(!bad.recognized);
    assert(!bad.diagnostics.empty());
    assert(std::string(language_dimension_name(LanguageDimension::MemoryModel)) == "Memory model");
    return 0;
}
