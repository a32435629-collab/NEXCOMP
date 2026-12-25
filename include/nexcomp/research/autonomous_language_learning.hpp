#pragma once

#include "nexcomp/core/knowledge_base.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class LanguageFactCategory { Syntax, Types, Memory, Execution };

struct LanguageFactEvidence {
    int document_id{};
    std::string url;
    std::string title;
    std::string fetched_at;
};

struct LanguageFact {
    std::string language_id;
    LanguageFactCategory category{LanguageFactCategory::Syntax};
    std::string text;
    std::string normalized;
    std::vector<LanguageFactEvidence> evidence;
    bool corroborated{false};
    double confidence{};
    std::size_t version{};
};

struct AutonomousLanguageLearningReport {
    std::string language_id;
    std::size_t documents_examined{};
    std::size_t candidate_facts{};
    std::size_t corroborated_facts{};
    std::size_t unverified_facts{};
    std::size_t rejected_facts{};
    std::size_t new_versions{};
    std::vector<LanguageFact> facts;
    std::vector<std::string> diagnostics;
};

class AutonomousLanguageLearningEngine {
public:
    [[nodiscard]] AutonomousLanguageLearningReport learn(
        const KnowledgeBase& knowledge,
        const std::string& language_id,
        const std::string& version_database_path) const;
};

[[nodiscard]] const char* language_fact_category_name(LanguageFactCategory category) noexcept;

} // namespace nexcomp::research
