#pragma once

#include "nexcomp/core/knowledge_base.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

struct ResearchItem {
    std::string url;
    std::string title;
    std::string status;
    std::string detail;
};

struct ResearchReport {
    std::vector<ResearchItem> items;
    std::size_t indexed{};
    std::size_t skipped{};
    std::size_t failed{};
};

// Runs a bounded, curated research pass over official Microsoft MSVC material.
// Pages are treated as untrusted data: they are extracted and indexed, never executed.
[[nodiscard]] ResearchReport study_msvc(KnowledgeBase& knowledge);

} // namespace nexcomp::research
