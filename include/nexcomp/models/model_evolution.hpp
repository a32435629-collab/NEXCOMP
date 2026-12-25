#pragma once

#include "nexcomp/models/autonomous_training.hpp"
#include "nexcomp/models/model_benchmark.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace nexcomp::models {

struct ModelEvolutionOptions {
    TrainingSearchSpace initial_search{};
    std::size_t generations{3};
    std::size_t maximum_trials_per_generation{24};
    std::size_t maximum_total_trials{72};
    std::filesystem::path history_file;
};

struct ModelEvolutionGeneration {
    std::size_t generation{};
    std::string model_version;
    std::size_t trials{};
    std::size_t selected_trial{};
    std::string architecture;
    std::size_t hidden_features{};
    float learning_rate{};
    OptimizerKind optimizer{OptimizerKind::Adam};
    float validation_loss{};
    bool published{false};
    std::string diagnostic;
};

struct ModelEvolutionReport {
    bool published{false};
    std::optional<std::size_t> best_generation;
    std::string best_version;
    float best_validation_loss{};
    std::optional<ModelBenchmarkResult> final_benchmark;
    std::vector<ModelEvolutionGeneration> generations;
    std::vector<std::string> diagnostics;
};

// Evolves bounded search spaces using the best validation result from the
// preceding generation. Holdout data is evaluated once, after evolution.
class ModelEvolutionEngine {
public:
    explicit ModelEvolutionEngine(const ModelRegistry& registry) noexcept;
    [[nodiscard]] ModelEvolutionReport evolve(
        const ModelCreationRequest& request, const Dataset& training_data,
        const Dataset& holdout, BenchmarkTask task,
        const ModelEvolutionOptions& options = {}) const;
private:
    const ModelRegistry& registry_;
};

} // namespace nexcomp::models
