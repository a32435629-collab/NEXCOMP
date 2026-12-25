#pragma once
#include "nexcomp/core/knowledge_base.hpp"
#include <string>
#include <vector>

namespace nexcomp {
struct ReasoningResult {
    std::string response;
    std::vector<Document> sources;
    double confidence{};
};

// Evidence-grounded reasoning: retrieves local sources, ranks relevant passages,
// and refuses to invent an answer when the knowledge base has no evidence.
class ReasoningCore {
public:
    ReasoningResult think(const KnowledgeBase& knowledge, const std::string& question) const;
};
}
