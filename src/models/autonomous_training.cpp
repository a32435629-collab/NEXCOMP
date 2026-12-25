#include "nexcomp/models/autonomous_training.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace nexcomp::models {
namespace {

struct TemporaryDirectory {
    std::filesystem::path path;
    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

bool better_trial(const TrainingTrialResult& candidate,
                  const TrainingTrialResult& current) noexcept {
    if (candidate.validation_loss != current.validation_loss)
        return candidate.validation_loss < current.validation_loss;
    if (candidate.test_accuracy != current.test_accuracy)
        return candidate.test_accuracy > current.test_accuracy;
    return candidate.index < current.index;
}

void publish_selected(const ModelRegistry& registry, const ModelMetadata& metadata,
                      const TrainableModel& model, const std::string& architecture,
                      std::filesystem::path& destination) {
    ModelMetadata published_metadata = metadata;
    published_metadata.architecture = architecture;
    if (architecture == "MLP") {
        const auto* typed = dynamic_cast<const MLP*>(&model);
        if (!typed) throw std::logic_error("Selected MLP trial has an incompatible model type");
        destination = registry.save_mlp(published_metadata, *typed);
        return;
    }
    if (architecture == "Sequential") {
        const auto* typed = dynamic_cast<const SequentialModel*>(&model);
        if (!typed) throw std::logic_error("Selected Sequential trial has an incompatible model type");
        destination = registry.save_sequential(published_metadata, *typed);
        return;
    }
    throw std::logic_error("Unsupported selected model architecture");
}

} // namespace

AutonomousTrainingEngine::AutonomousTrainingEngine(const ModelRegistry& registry) noexcept
    : registry_(registry) {}

AutonomousTrainingReport AutonomousTrainingEngine::train(
    const ModelCreationRequest& base_request, const Dataset& dataset,
    const TrainingSearchSpace& search) const {
    if (search.architectures.empty() || search.hidden_features.empty() ||
        search.learning_rates.empty() || search.optimizers.empty() ||
        search.maximum_trials == 0 || search.maximum_trials > 256)
        throw std::invalid_argument("Training search space is empty or exceeds the 256-trial safety limit");
    for (const float rate : search.learning_rates) {
        if (!std::isfinite(rate) || rate <= 0.0F)
            throw std::invalid_argument("Search learning rates must be finite and positive");
    }
    for (const auto width : search.hidden_features) {
        if (width == 0 || width > 65536)
            throw std::invalid_argument("Search hidden widths must be in [1, 65536]");
    }

    const auto started = std::chrono::steady_clock::now().time_since_epoch().count();
    TemporaryDirectory temporary{
        std::filesystem::temp_directory_path() /
        ("nexcomp_training_search_" + std::to_string(started))};
    std::filesystem::create_directories(temporary.path);

    AutonomousTrainingReport report;
    std::unique_ptr<TrainableModel> selected_model;
    std::string selected_architecture;
    TrainingTrialResult best{};
    bool have_best = false;
    std::size_t trial_index = 0;

    for (const auto& architecture : search.architectures) {
        for (const auto width : search.hidden_features) {
            for (const float rate : search.learning_rates) {
                for (const auto optimizer : search.optimizers) {
                    if (trial_index >= search.maximum_trials) break;
                    ModelCreationRequest request = base_request;
                    request.architecture = architecture;
                    request.hidden_features = width;
                    request.training.learning_rate = rate;
                    request.training.optimizer = optimizer;

                    const auto trial_root = temporary.path / ("trial_" + std::to_string(trial_index));
                    ModelRegistry trial_registry(trial_root);
                    AutonomousModelCreator creator(trial_registry);
                    TrainingTrialResult trial;
                    trial.index = trial_index;
                    trial.architecture = architecture;
                    trial.hidden_features = width;
                    trial.learning_rate = rate;
                    trial.optimizer = optimizer;
                    try {
                        auto result = creator.create(request, dataset);
                        trial.validation_loss = result.validation_loss;
                        trial.test_loss = result.test_loss;
                        trial.test_accuracy = result.test_accuracy;
                        trial.quality_gate_passed = result.published;
                        trial.rejection_reason = result.rejection_reason;
                        if (result.published && std::isfinite(trial.validation_loss) &&
                            (!have_best || better_trial(trial, best))) {
                            best = trial;
                            have_best = true;
                            selected_architecture = result.model &&
                                dynamic_cast<MLP*>(result.model.get()) ? "MLP" : "Sequential";
                            selected_model = std::move(result.model);
                        }
                    } catch (const std::exception& error) {
                        trial.rejection_reason = error.what();
                    }
                    report.trials.push_back(std::move(trial));
                    ++trial_index;
                }
                if (trial_index >= search.maximum_trials) break;
            }
            if (trial_index >= search.maximum_trials) break;
        }
        if (trial_index >= search.maximum_trials) break;
    }

    if (!have_best || !selected_model) {
        report.diagnostics.emplace_back(
            "No candidate passed the existing held-out quality gate; nothing was published.");
        return report;
    }

    publish_selected(registry_, base_request.metadata, *selected_model,
                     selected_architecture, report.artifact_directory);
    report.published = true;
    report.selected_trial = best.index;
    report.best_validation_loss = best.validation_loss;
    return report;
}

} // namespace nexcomp::models
