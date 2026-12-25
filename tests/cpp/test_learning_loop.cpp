#include "nexcomp/research/learning_loop.hpp"

#include <cassert>
#include <filesystem>
#include <string>
#include <vector>

using namespace nexcomp;
using namespace nexcomp::models;
using namespace nexcomp::research;

namespace {

std::optional<Dataset> make_dataset(const std::vector<TrainingExample>& examples) {
    if (examples.size() < 2) return std::nullopt;
    std::vector<float> inputs;
    std::vector<float> labels;
    for (int i = 0; i < 100; ++i) {
        const float x = -1.0F + 2.0F * static_cast<float>(i) / 99.0F;
        inputs.push_back(x);
        inputs.push_back(x * 0.25F);
        labels.push_back(x >= 0.0F ? 1.0F : 0.0F);
    }
    return Dataset(Tensor({100, 2}, std::move(inputs)),
                   Tensor({100, 1}, std::move(labels)));
}

WebResearchReport seed_research(KnowledgeBase& db,
                                const std::vector<std::string>&,
                                const WebResearchOptions&) {
    const std::string claim =
        "A compiler is a software tool that translates source code into machine code. "
        "This technical reference explains implementation details for software developers. "
        "It describes supported environments and documents behavior with reproducible examples. "
        "The information is intended to help engineers understand the platform.";
    std::size_t indexed = 0;
    if (db.save("https://docs-one.example/compiler", "Compiler", claim)) ++indexed;
    if (db.save("https://docs-two.example/compiler", "Compiler", claim)) ++indexed;
    WebResearchReport report;
    report.indexed = indexed;
    return report;
}

LearningGoal goal_for(const std::string& id) {
    LearningGoal goal;
    goal.capability.task = "code-classification";
    goal.capability.architecture = "Sequential";
    goal.capability.input_features = 2;
    goal.model.metadata.id = id;
    goal.model.metadata.name = "Code Classifier";
    goal.model.metadata.task = "code-classification";
    goal.model.metadata.version_major = 1;
    goal.model.architecture = "Sequential";
    goal.model.minimum_accuracy = 0.90F;
    goal.model.training.epochs = 180;
    goal.model.training.batch_size = 16;
    goal.model.training.learning_rate = 0.01F;
    goal.model.training.early_stopping_patience = 20;
    goal.model.training.seed = 23;
    goal.seed_urls = {"https://research.example/start"};
    goal.minimum_training_examples = 1;
    return goal;
}

} // namespace

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_learning_loop_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root);

    {
        KnowledgeBase knowledge((root / "knowledge.db").string());
        ModelRegistry registry(root / "models");
        AutonomousLearningLoop loop(knowledge, registry,
            [&](const auto& seeds, const auto& options) {
                return seed_research(knowledge, seeds, options);
            });

        auto goal = goal_for("loop_classifier");
        auto report = loop.run(goal, make_dataset);
        assert(report.research_attempted);
        assert(report.research.indexed == 2);
        assert(report.extraction.corroborated >= 1);
        assert(report.eligible_training_examples >= 1);
        assert(report.dataset_built);
        assert(report.dataset_samples == 100);
        assert(report.model_published);
        assert(report.capability_verified);
        assert(report.creation.has_value());
        assert(report.creation->test_accuracy >= goal.model.minimum_accuracy);

        // A second pass must reuse the existing capability rather than publish
        // another immutable version or perform another research pass.
        auto second = loop.run(goal, make_dataset);
        assert(second.capability_already_available);
        assert(second.capability_verified);
        assert(!second.research_attempted);
        assert(registry.versions("loop_classifier").size() == 1);

        // Missing training examples stop the loop before dataset construction.
        LearningGoal missing = goal_for("missing_classifier");
        missing.capability.task = "another-classification";
        missing.model.metadata.task = "another-classification";
        missing.minimum_training_examples = 1000;
        auto stopped = loop.run(missing, make_dataset);
        assert(!stopped.model_published);
        assert(!stopped.dataset_built);
        assert(!stopped.stopped_reason.empty());
        assert(registry.versions("missing_classifier").empty());
    }

    std::filesystem::remove_all(root, ec);
    return 0;
}
