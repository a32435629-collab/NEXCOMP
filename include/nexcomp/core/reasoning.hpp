#pragma once
#include "nexcomp/core/knowledge_base.hpp"
#include <string>
#include <vector>

namespace nexcomp {
struct ReasoningResult {
    std::string response;
    // Documents that contributed at least one selected evidence passage.
    std::vector<Document> sources;
};

// Local evidence analysis: UTF-8 tokenization, passage ranking, source diversity,
// and explicit reporting of retrieval coverage and current reasoning limitations.
class ReasoningCore {
public:
    ReasoningResult think(const KnowledgeBase& knowledge, const std::string& question) const;
};
}
