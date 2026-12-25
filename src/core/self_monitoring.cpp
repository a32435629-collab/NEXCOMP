#include "nexcomp/core/self_monitoring.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace nexcomp {

SelfMonitoringReport SelfMonitoringEngine::inspect(
    const SelfMonitoringOptions& options) const {
    if (options.max_records == 0 || options.max_records > 10000 ||
        options.max_links == 0 || options.max_links > 20000 ||
        !std::isfinite(options.low_confidence_threshold) ||
        options.low_confidence_threshold < 0.0 ||
        options.low_confidence_threshold > 1.0) {
        throw std::invalid_argument("Self-monitoring limits or confidence threshold are invalid");
    }

    SelfMonitoringReport report;
    const auto records = memory_.list(options.max_records);
    const auto links = memory_.all_links(options.max_links);
    report.records_examined = records.size();
    report.links_examined = links.size();
    report.truncated = records.size() == options.max_records ||
                        links.size() == options.max_links;

    std::unordered_set<std::string> keys;
    std::unordered_map<std::string, std::size_t> kinds;
    keys.reserve(records.size());
    for (const auto& record : records) {
        keys.insert(record.key);
        ++kinds[record.kind];
        if (record.content.empty()) ++report.empty_records;
        if (!std::isfinite(record.confidence) ||
            record.confidence < options.low_confidence_threshold)
            ++report.low_confidence_records;

        if (record.kind == "research_plan_step") ++report.research_plans;
        else if (record.kind == "research_hypothesis") ++report.hypotheses;
        else if (record.kind == "experiment_run") ++report.experiment_runs;
        else if (record.kind == "research_insight") ++report.research_insights;
    }
    report.records_by_kind = kinds.size();

    for (const auto& link : links) {
        if (!keys.contains(link.from_key) || !keys.contains(link.to_key))
            ++report.orphan_links;
    }

    if (report.empty_records != 0)
        report.findings.push_back({"MEM001", "warning",
            "Persistent records with empty content were found.", report.empty_records});
    if (report.low_confidence_records != 0)
        report.findings.push_back({"MEM002", "warning",
            "Records fall below the configured confidence threshold.", report.low_confidence_records});
    if (report.orphan_links != 0)
        report.findings.push_back({"MEM003", "warning",
            "Relationships reference records outside the inspected record window.", report.orphan_links});
    if (report.truncated)
        report.findings.push_back({"MON001", "info",
            "Inspection reached a configured record or link limit; counts may be incomplete.", 1});
    if (report.records_examined == 0)
        report.findings.push_back({"MON002", "info",
            "Persistent memory contains no records in the inspected window.", 1});

    if (report.empty_records != 0)
        report.recommendations.push_back("Review empty records and repair or retire them through an explicit maintenance operation.");
    if (report.low_confidence_records != 0)
        report.recommendations.push_back("Revalidate low-confidence records against their retained provenance before relying on them.");
    if (report.orphan_links != 0)
        report.recommendations.push_back("Check whether relationship targets were pruned or excluded by the inspection limit.");
    if (report.truncated)
        report.recommendations.push_back("Repeat inspection with larger bounds before treating these counts as complete.");
    if (report.findings.empty())
        report.recommendations.push_back("No configured memory-integrity warning was detected in the inspected window.");

    std::ostringstream key;
    key << "self-monitoring/" << report.records_examined << '/'
        << report.links_examined << '/' << report.low_confidence_records << '/'
        << report.empty_records << '/' << report.orphan_links;
    report.report_key = key.str();

    if (options.persist_report) {
        std::ostringstream content;
        content << "Records examined: " << report.records_examined << '\n'
                << "Links examined: " << report.links_examined << '\n'
                << "Distinct record kinds: " << report.records_by_kind << '\n'
                << "Low confidence records: " << report.low_confidence_records << '\n'
                << "Empty records: " << report.empty_records << '\n'
                << "Orphan links: " << report.orphan_links << '\n'
                << "Research plan steps: " << report.research_plans << '\n'
                << "Hypotheses: " << report.hypotheses << '\n'
                << "Experiment runs: " << report.experiment_runs << '\n'
                << "Research insights: " << report.research_insights << '\n'
                << "Truncated: " << (report.truncated ? "yes" : "no");
        report.persisted = memory_.remember("self_monitoring_report",
            report.report_key, content.str(), 1.0,
            "self-monitoring:deterministic-memory-audit");
    }
    return report;
}

} // namespace nexcomp
