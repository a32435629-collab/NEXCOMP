#pragma once

#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/net/http_client.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace nexcomp::research {

struct WebResearchOptions {
    std::size_t max_pages{12};
    std::size_t max_depth{2};
    std::size_t max_links_per_page{32};
    bool obey_robots{true};
};

struct WebResearchItem {
    std::string url;
    std::string title;
    std::string status;
    std::size_t depth{};
};

struct WebResearchReport {
    std::vector<WebResearchItem> items;
    std::size_t indexed{};
    std::size_t skipped{};
    std::size_t blocked{};
    std::size_t failed{};
};

// Bounded, same-origin crawler. Remote pages are untrusted data and are never executed.
// Fetch injection keeps the crawler deterministic and testable without network access.
class WebResearchEngine {
public:
    using Fetch = std::function<HttpResponse(const std::string&)>;

    explicit WebResearchEngine(KnowledgeBase& knowledge, Fetch fetch = {});
    [[nodiscard]] WebResearchReport run(const std::vector<std::string>& seed_urls,
                                        const WebResearchOptions& options = {}) const;

private:
    KnowledgeBase& knowledge_;
    Fetch fetch_;
};

} // namespace nexcomp::research
