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
};

struct TrainingResult {
    std::vector<float> epoch_losses;
    [[nodiscard]] float initial_loss() const noexcept;
    [[nodiscard]] float final_loss() const noexcept;
};

class Trainer {
public:
    [[nodiscard]] TrainingResult fit(MLP& model, const Dataset& dataset,
                                     const TrainingOptions& options = {}) const;
    [[nodiscard]] float evaluate(const MLP& model, const Dataset& dataset,
                                 std::size_t batch_size = 128) const;
};

} // namespace nexcomp::models
