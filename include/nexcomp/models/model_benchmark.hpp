#pragma once

#include "nexcomp/models/model_registry.hpp"
#include "nexcomp/models/training.hpp"

#include <optional>
#include <string>
#include <vector>

namespace nexcomp::models {

enum class BenchmarkTask { Regression, Classification };

struct ModelBenchmarkResult {
    std::string model_id;
    std::string version;
    std::string architecture;
    BenchmarkTask task{BenchmarkTask::Regression};
    std::size_t samples{};
    float loss{};
    std::optional<float> accuracy;
    bool valid{false};
    std::string diagnostic;
};

struct ModelBenchmarkReport {
    std::vector<ModelBenchmarkResult> results;
    std::optional<std::size_t> best_result;
    std::size_t evaluated{};
    std::size_t rejected{};
    std::vector<std::string> diagnostics;
};

// Evaluates immutable registry versions on the same caller-supplied holdout set.
// Classification uses cross-entropy + accuracy; regression uses MSE.
class ModelBenchmarkEngine {
public:
    explicit ModelBenchmarkEngine(const ModelRegistry& registry) noexcept;
    [[nodiscard]] ModelBenchmarkResult evaluate(
        const std::string& model_id, const std::string& version,
        const Dataset& holdout, BenchmarkTask task) const;
    [[nodiscard]] ModelBenchmarkReport compare_versions(
        const std::string& model_id, const Dataset& holdout,
        BenchmarkTask task, std::size_t maximum_versions = 64) const;
private:
    const ModelRegistry& registry_;
};

} // namespace nexcomp::models
