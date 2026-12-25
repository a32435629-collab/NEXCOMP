#pragma once

#include "nexcomp/core/knowledge_base.hpp"
#include "nexcomp/models/model_creation.hpp"
#include "nexcomp/models/model_discovery.hpp"
#include "nexcomp/research/knowledge_extraction.hpp"
#include "nexcomp/research/web_research.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace nexcomp::research {

struct LearningGoal {
    models::ModelCapabilityRequest capability;
    models::ModelCreationRequest model;
    std::vector<std::string> seed_urls;
    WebResearchOptions research_options;
    std::size_t minimum_training_examples{2};
};

struct LearningLoopReport {
    bool capability_already_available{false};
    bool research_attempted{false};
    WebResearchReport research;
    KnowledgeExtractionReport extraction;
    std::size_t eligible_training_examples{0};
    std::size_t dataset_samples{0};
    bool dataset_built{false};
    bool model_published{false};
    bool capability_verified{false};
    std::string stopped_reason;
    std::optional<models::ModelCreationReport> creation;
};

// The builder is domain-specific: it must turn provenance-backed text examples
// into numeric tensors and must not invent labels. The loop only supplies
// corroborated, non-conflicting examples to it.
class AutonomousLearningLoop {
public:
    using Research = std::function<WebResearchReport(
        const std::vector<std::string>&, const WebResearchOptions&)>;
    using DatasetBuilder = std::function<std::optional<models::Dataset>(
        const std::vector<TrainingExample>&)>;

    AutonomousLearningLoop(KnowledgeBase& knowledge,
                           const models::ModelRegistry& registry,
                           Research research = {});

    [[nodiscard]] LearningLoopReport run(const LearningGoal& goal,
                                         const DatasetBuilder& build_dataset) const;

private:
    KnowledgeBase& knowledge_;
    const models::ModelRegistry& registry_;
    Research research_;
};

} // namespace nexcomp::research
