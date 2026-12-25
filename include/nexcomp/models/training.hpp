#pragma once

#include "nexcomp/models/dataset.hpp"
#include "nexcomp/models/layers.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexcomp::models {

enum class OptimizerKind { SGD, Adam };

struct TrainingOptions {
    std::size_t epochs{100};
    std::size_t batch_size{16};
    float learning_rate{0.001F};
    OptimizerKind optimizer{OptimizerKind::Adam};
    bool shuffle{true};
    std::uint32_t seed{1};
    std::size_t early_stopping_patience{0};
    float min_delta{0.0F};
};

struct TrainingResult {
    std::vector<float> epoch_losses;
    std::vector<float> validation_losses;
    std::vector<float> validation_accuracies;
    std::size_t epochs_trained{0};
    bool stopped_early{false};
    [[nodiscard]] float initial_loss() const noexcept;
    [[nodiscard]] float final_loss() const noexcept;
};

class Trainer {
public:
    [[nodiscard]] TrainingResult fit(TrainableModel& model, const Dataset& dataset,
                                     const TrainingOptions& options = {}) const;
    [[nodiscard]] TrainingResult fit_classifier(TrainableModel& model, const Dataset& training,
                                                const Dataset& validation,
                                                const TrainingOptions& options = {}) const;
    [[nodiscard]] float evaluate_classification_loss(const TrainableModel& model, const Dataset& dataset,
                                                     std::size_t batch_size = 128) const;
    [[nodiscard]] float accuracy(const TrainableModel& model, const Dataset& dataset,
                                 std::size_t batch_size = 128) const;
    [[nodiscard]] float evaluate(const TrainableModel& model, const Dataset& dataset,
                                 std::size_t batch_size = 128) const;
};

} // namespace nexcomp::models
