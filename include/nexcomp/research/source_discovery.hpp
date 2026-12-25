#pragma once

#include "nexcomp/net/http_client.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace nexcomp::research {

enum class SourceKind { OfficialDocumentation, Specification, GitHubRepository };

struct SourceCandidate {
    std::string title;
    std::string url;
    std::string description;
    std::string domain;
    SourceKind kind{SourceKind::OfficialDocumentation};
    double relevance{0.0};
    double trust{0.0};
    std::size_t popularity{0};
};

struct SourceDiscoveryOptions {
    std::size_t max_results{12};
    std::size_t github_results{8};
    double minimum_relevance{0.05};
    bool include_github{true};
};

struct SourceDiscoveryReport {
    std::string topic;
    std::vector<SourceCandidate> candidates;
    bool catalog_searched{false};
    bool github_searched{false};
    bool github_succeeded{false};
    std::string diagnostic;
};

// Finds candidate sources; it does not fetch or execute their content.
// GitHub Search is a public read-only API. Tests can inject deterministic HTTP.
class SourceDiscoveryEngine {
public:
    using Fetch = std::function<HttpResponse(const std::string&)>;

    explicit SourceDiscoveryEngine(Fetch fetch = {});
    [[nodiscard]] SourceDiscoveryReport discover(
        const std::string& topic,
        const SourceDiscoveryOptions& options = {}) const;

private:
    Fetch fetch_;
};

} // namespace nexcomp::research
