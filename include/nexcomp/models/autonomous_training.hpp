#pragma once

#include "nexcomp/models/model_creation.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace nexcomp::models {

struct TrainingSearchSpace {
    std::vector<std::string> architectures{"MLP", "Sequential"};
    std::vector<std::size_t> hidden_features{8, 16, 32};
    std::vector<float> learning_rates{0.001F, 0.01F};
    std::vector<OptimizerKind> optimizers{OptimizerKind::Adam, OptimizerKind::SGD};
    std::size_t maximum_trials{24};
};

struct TrainingTrialResult {
    std::size_t index{};
    std::string architecture;
    std::size_t hidden_features{};
    float learning_rate{};
    OptimizerKind optimizer{OptimizerKind::Adam};
    bool quality_gate_passed{false};
    float validation_loss{};
    float test_loss{};
    float test_accuracy{};
    std::string rejection_reason;
};

struct AutonomousTrainingReport {
    bool published{false};
    std::optional<std::size_t> selected_trial;
    float best_validation_loss{};
    std::filesystem::path artifact_directory;
    std::vector<TrainingTrialResult> trials;
    std::vector<std::string> diagnostics;
};

// Runs a bounded Cartesian search. Trial artifacts are isolated and discarded;
// only the validation-selected model that passes its held-out quality gate is published.
class AutonomousTrainingEngine {
public:
    explicit AutonomousTrainingEngine(const ModelRegistry& registry) noexcept;
    [[nodiscard]] AutonomousTrainingReport train(
        const ModelCreationRequest& base_request, const Dataset& dataset,
        const TrainingSearchSpace& search = {}) const;
private:
    const ModelRegistry& registry_;
};

} // namespace nexcomp::models
