#pragma once

#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/research/web_research.hpp"

#include <string>
#include <vector>

namespace nexcomp::research {

struct LanguageConstruct {
    std::string category;
    std::string description;
};

struct LanguageProfile {
    std::string id;
    std::string name;
    std::vector<std::string> aliases;
    std::string paradigm;
    std::string type_system;
    std::string memory_model;
    std::string execution_model;
    std::vector<std::string> extensions;
    std::vector<LanguageConstruct> constructs;
    std::vector<std::string> official_sources;
};

struct LanguageStudyReport {
    LanguageProfile profile;
    WebResearchReport research;
    bool recognized{false};
    std::vector<std::string> diagnostics;
};

class LanguageKnowledgeEngine {
public:
    [[nodiscard]] std::vector<LanguageProfile> languages() const;
    [[nodiscard]] bool resolve(const std::string& name, LanguageProfile& profile) const;
    [[nodiscard]] LanguageStudyReport study(
        KnowledgeBase& knowledge,
        const std::string& language,
        WebResearchEngine::Fetch fetch = {}) const;
};

} // namespace nexcomp::research
