#pragma once

#include "nexcomp/net/http_client.hpp"
#include "nexcomp/research/code_analysis.hpp"
#include "nexcomp/research/architecture_analysis.hpp"
#include "nexcomp/research/semantic_architecture.hpp"
#include "nexcomp/research/deep_code_intelligence.hpp"
#include "nexcomp/research/cross_language_intelligence.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace nexcomp::research {

enum class RepositoryFileKind {
    Source, Header, Documentation, Specification, Manifest, Other
};

struct RepositoryFile {
    std::string path;
    std::string language;
    RepositoryFileKind kind{RepositoryFileKind::Other};
    std::size_t size{};
};

struct IncludeReference {
    std::string from;
    std::string requested;
    std::string resolved;
};

struct RepositoryAnalysisOptions {
    std::size_t max_tree_entries{4000};
    std::size_t max_source_files{32};
    std::size_t max_file_bytes{128 * 1024};
    std::size_t max_total_source_bytes{1024 * 1024};
};

struct RepositoryAnalysisReport {
    std::string repository;
    std::string default_branch;
    std::vector<RepositoryFile> files;
    std::vector<std::string> directories;
    std::vector<std::string> manifests;
    std::vector<std::string> entry_points;
    std::vector<IncludeReference> include_references;
    std::vector<std::pair<std::string, std::size_t>> languages;
    CodeAnalysisReport code_analysis;
    ArchitectureAnalysisReport architecture;
    SemanticArchitectureReport semantic_architecture;
    DeepCodeIntelligenceReport code_intelligence;
    CrossLanguageIntelligenceReport cross_language_intelligence;
    std::size_t tree_entries{};
    std::size_t source_files{};
    std::size_t header_files{};
    std::size_t documentation_files{};
    std::size_t specification_files{};
    std::size_t manifest_files{};
    std::size_t analyzed_source_files{};
    std::size_t downloaded_source_bytes{};
    bool tree_truncated{false};
    std::vector<std::string> diagnostics;
};

class RepositoryAnalyzer {
public:
    using Fetch = std::function<HttpResponse(const std::string&)>;
    explicit RepositoryAnalyzer(Fetch fetch = {});
    [[nodiscard]] RepositoryAnalysisReport analyze(
        const std::string& github_repository,
        const RepositoryAnalysisOptions& options = {}) const;

private:
    Fetch fetch_;
};

} // namespace nexcomp::research
