#include "nexcomp/research/learning_loop.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace nexcomp::research {
namespace {

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

} // namespace

AutonomousLearningLoop::AutonomousLearningLoop(KnowledgeBase& knowledge,
                                               const models::ModelRegistry& registry,
                                               Research research)
    : knowledge_(knowledge), registry_(registry), research_(std::move(research)) {}

LearningLoopReport AutonomousLearningLoop::run(
    const LearningGoal& goal, const DatasetBuilder& build_dataset) const {
    if (!build_dataset)
        throw std::invalid_argument("Autonomous learning requires a domain-specific dataset builder");
    if (goal.model.metadata.id.empty() || goal.model.metadata.name.empty() ||
        goal.model.metadata.task.empty())
        throw std::invalid_argument("Learning goal requires model id, name and task");
    if (goal.minimum_training_examples == 0)
        throw std::invalid_argument("Minimum training example count must be positive");
    if (goal.seed_urls.empty())
        throw std::invalid_argument("Learning goal requires at least one research seed URL");

    auto capability = goal.capability;
    if (capability.task.empty()) capability.task = goal.model.metadata.task;
    if (lowercase(capability.task) != lowercase(goal.model.metadata.task))
        throw std::invalid_argument("Capability task must match model metadata task");
    if (capability.architecture.empty() || lowercase(capability.architecture) == "auto")
        capability.architecture = goal.model.architecture.empty() ||
            lowercase(goal.model.architecture) == "auto" ? "MLP" : goal.model.architecture;

    LearningLoopReport report;
    const models::AutoModelDiscovery discovery(registry_);
    const auto before = discovery.discover(capability);
    if (before.satisfied) {
        report.capability_already_available = true;
        report.capability_verified = true;
        report.stopped_reason = "A compatible model capability is already registered";
        return report;
    }

    report.research_attempted = true;
    if (research_) {
        report.research = research_(goal.seed_urls, goal.research_options);
    } else {
        report.research = WebResearchEngine(knowledge_).run(
            goal.seed_urls, goal.research_options);
    }

    report.extraction = KnowledgeExtractionEngine(knowledge_).run();
    report.eligible_training_examples = report.extraction.training_examples.size();
    if (report.eligible_training_examples < goal.minimum_training_examples) {
        report.stopped_reason =
            "Insufficient corroborated, non-conflicting training examples";
        return report;
    }

    auto dataset = build_dataset(report.extraction.training_examples);
    if (!dataset) {
        report.stopped_reason = "The domain-specific dataset builder declined the examples";
        return report;
    }
    report.dataset_built = true;
    report.dataset_samples = dataset->size();
    if (dataset->size() < 5) {
        report.stopped_reason = "The generated dataset contains fewer than five samples";
        return report;
    }
    if (capability.input_features != 0 &&
        capability.input_features != dataset->input_features()) {
        report.stopped_reason = "Generated dataset input dimensions do not match the requested capability";
        return report;
    }

    auto creation_request = goal.model;
    creation_request.metadata.task = capability.task;
    creation_request.architecture = capability.architecture;
    report.creation.emplace(
        models::AutonomousModelCreator(registry_).create(creation_request, *dataset));
    report.model_published = report.creation->published;
    if (!report.model_published) {
        report.stopped_reason = report.creation->rejection_reason.empty()
            ? "Model creation rejected publication" : report.creation->rejection_reason;
        return report;
    }

    auto verified_request = capability;
    verified_request.input_features = dataset->input_features();
    report.capability_verified = discovery.discover(verified_request).satisfied;
    if (!report.capability_verified) {
        report.stopped_reason =
            "Model was published, but registry discovery could not verify the requested capability";
        return report;
    }

    report.stopped_reason = "Research, extraction, dataset preparation, training and quality-gated publication completed";
    return report;
}

} // namespace nexcomp::research
