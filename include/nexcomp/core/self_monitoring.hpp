#pragma once

#include "nexcomp/core/persistent_memory.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nexcomp {

struct SelfMonitoringOptions {
    std::size_t max_records{2000};
    std::size_t max_links{4000};
    double low_confidence_threshold{0.35};
    bool persist_report{true};
};

struct MonitoringFinding {
    std::string code;
    std::string severity;
    std::string message;
    std::size_t count{};
};

struct SelfMonitoringReport {
    std::size_t records_examined{};
    std::size_t links_examined{};
    std::size_t records_by_kind{};
    std::size_t low_confidence_records{};
    std::size_t empty_records{};
    std::size_t orphan_links{};
    std::size_t research_plans{};
    std::size_t hypotheses{};
    std::size_t experiment_runs{};
    std::size_t research_insights{};
    bool truncated{false};
    bool persisted{false};
    std::string report_key;
    std::vector<MonitoringFinding> findings;
    std::vector<std::string> recommendations;
};

// Audits persistent application state. It reports observable conditions only;
// it does not claim to monitor OS processes, hardware, or model quality.
class SelfMonitoringEngine {
public:
    explicit SelfMonitoringEngine(PersistentMemory& memory) : memory_(memory) {}

    [[nodiscard]] SelfMonitoringReport inspect(
        const SelfMonitoringOptions& options = {}) const;

private:
    PersistentMemory& memory_;
};

} // namespace nexcomp
