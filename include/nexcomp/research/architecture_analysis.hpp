#pragma once

#include "nexcomp/research/code_analysis.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp::research {

struct ArchitectureFile {
    std::string path;
    std::string kind;
    bool entry_point{false};
};

struct ArchitectureInclude {
    std::string from;
    std::string to;
};

struct ArchitectureEdge {
    std::string from;
    std::string to;
    std::string kind;
    std::size_t line{};
};

struct ArchitectureNode {
    std::string path;
    std::string layer;
    std::size_t incoming{};
    std::size_t outgoing{};
    double centrality{};
    bool entry_point{false};
};

struct ArchitectureCycle {
    std::vector<std::string> files;
};

struct ArchitectureHotspot {
    std::string path;
    std::size_t score{};
    std::string reason;
};

struct ArchitectureAnalysisReport {
    std::vector<ArchitectureNode> nodes;
    std::vector<ArchitectureEdge> edges;
    std::vector<ArchitectureCycle> cycles;
    std::vector<ArchitectureHotspot> hotspots;
    std::vector<std::string> layers;
    std::size_t unresolved_include_edges{};
    std::size_t unresolved_symbol_edges{};
    std::vector<std::string> diagnostics;
};

class ArchitectureAnalyzer {
public:
    [[nodiscard]] ArchitectureAnalysisReport analyze(
        const std::vector<ArchitectureFile>& files,
        const std::vector<ArchitectureInclude>& includes,
        const CodeAnalysisReport& code) const;
};

} // namespace nexcomp::research
