#include "nexcomp/models/autonomous_training.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <vector>

using namespace nexcomp::models;

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_autonomous_training_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    ModelRegistry registry(root);
    AutonomousTrainingEngine engine(registry);

    std::vector<float> x, y;
    for (int i = 0; i < 120; ++i) {
        const float value = -1.0F + 2.0F * static_cast<float>(i) / 119.0F;
        x.push_back(value);
        x.push_back(value * 0.3F);
        y.push_back(value >= 0.0F ? 1.0F : 0.0F);
    }
    Dataset data(Tensor({120, 2}, std::move(x)), Tensor({120, 1}, std::move(y)));

    ModelCreationRequest request;
    request.metadata.id = "searched_classifier";
    request.metadata.name = "Searched Classifier";
    request.metadata.task = "binary-classification";
    request.metadata.version_major = 1;
    request.metadata.version_minor = 0;
    request.metadata.version_patch = 0;
    request.minimum_accuracy = 0.85F;
    request.training.epochs = 120;
    request.training.batch_size = 16;
    request.training.seed = 23;
    request.training.early_stopping_patience = 15;

    TrainingSearchSpace space;
    space.architectures = {"MLP", "Sequential"};
    space.hidden_features = {8, 16};
    space.learning_rates = {0.005F, 0.01F};
    space.optimizers = {OptimizerKind::Adam};
    space.maximum_trials = 8;

    const auto report = engine.train(request, data, space);
    assert(report.trials.size() == 8);
    assert(report.published);
    assert(report.selected_trial.has_value());
    assert(std::isfinite(report.best_validation_loss));
    assert(std::filesystem::exists(report.artifact_directory / "model.nxm"));
    assert(registry.versions("searched_classifier").size() == 1);

    TrainingSearchSpace invalid;
    invalid.maximum_trials = 0;
    bool rejected = false;
    try { (void)engine.train(request, data, invalid); }
    catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);

    // A search where every candidate fails its gate must not publish anything.
    request.minimum_accuracy = 1.0F;
    request.training.epochs = 1;
    request.metadata.id = "must_not_publish";
    const auto failed = engine.train(request, data, space);
    assert(!failed.published);
    assert(!failed.selected_trial.has_value());
    assert(registry.versions("must_not_publish").empty());

    std::filesystem::remove_all(root, ec);
    return 0;
}
