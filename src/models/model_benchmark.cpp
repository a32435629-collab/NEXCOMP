#include "nexcomp/models/model_benchmark.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace nexcomp::models {
namespace {

bool better(const ModelBenchmarkResult& candidate,
            const ModelBenchmarkResult& current) noexcept {
    if (candidate.loss != current.loss) return candidate.loss < current.loss;
    if (candidate.accuracy && current.accuracy &&
        *candidate.accuracy != *current.accuracy)
        return *candidate.accuracy > *current.accuracy;
    return candidate.version < current.version;
}

} // namespace

ModelBenchmarkEngine::ModelBenchmarkEngine(const ModelRegistry& registry) noexcept
    : registry_(registry) {}

ModelBenchmarkResult ModelBenchmarkEngine::evaluate(
    const std::string& model_id, const std::string& version,
    const Dataset& holdout, BenchmarkTask task) const {
    if (model_id.empty() || version.empty() || holdout.size() == 0)
        throw std::invalid_argument("Benchmark requires a model id, version and non-empty holdout dataset");

    ModelBenchmarkResult result;
    result.model_id = model_id;
    result.version = version;
    result.task = task;
    result.samples = holdout.size();

    Trainer trainer;
    const auto metadata = registry_.read_metadata(model_id, version);
    result.architecture = metadata.architecture;
    if (metadata.architecture == "MLP") {
        auto registered = registry_.load_mlp(model_id, version);
        if (task == BenchmarkTask::Classification) {
            result.loss = trainer.evaluate_classification_loss(*registered.model, holdout);
            result.accuracy = trainer.accuracy(*registered.model, holdout);
        } else {
            result.loss = trainer.evaluate(*registered.model, holdout);
        }
    } else if (metadata.architecture == "Sequential") {
        auto registered = registry_.load_sequential(model_id, version);
        if (task == BenchmarkTask::Classification) {
            result.loss = trainer.evaluate_classification_loss(*registered.model, holdout);
            result.accuracy = trainer.accuracy(*registered.model, holdout);
        } else {
            result.loss = trainer.evaluate(*registered.model, holdout);
        }
    } else {
        result.diagnostic = "Unsupported registered architecture: " + metadata.architecture;
        return result;
    }

    result.valid = std::isfinite(result.loss) &&
        (!result.accuracy || (std::isfinite(*result.accuracy) &&
                              *result.accuracy >= 0.0F && *result.accuracy <= 1.0F));
    if (!result.valid) result.diagnostic = "Benchmark produced a non-finite or out-of-range metric";
    return result;
}

ModelBenchmarkReport ModelBenchmarkEngine::compare_versions(
    const std::string& model_id, const Dataset& holdout,
    BenchmarkTask task, std::size_t maximum_versions) const {
    if (maximum_versions == 0 || maximum_versions > 512)
        throw std::invalid_argument("maximum_versions must be in [1, 512]");
    ModelBenchmarkReport report;
    auto versions = registry_.versions(model_id);
    if (versions.size() > maximum_versions) {
        versions.resize(maximum_versions);
        report.diagnostics.emplace_back("Version list truncated to the configured maximum.");
    }
    for (const auto& version : versions) {
        try {
            auto result = evaluate(model_id, version, holdout, task);
            if (result.valid) {
                ++report.evaluated;
                if (!report.best_result ||
                    better(result, report.results[*report.best_result]))
                    report.best_result = report.results.size();
            } else {
                ++report.rejected;
            }
            report.results.push_back(std::move(result));
        } catch (const std::exception& error) {
            ++report.rejected;
            ModelBenchmarkResult failed;
            failed.model_id = model_id;
            failed.version = version;
            failed.task = task;
            failed.diagnostic = error.what();
            report.results.push_back(std::move(failed));
        }
    }
    if (!report.best_result)
        report.diagnostics.emplace_back("No registry version produced valid benchmark metrics.");
    return report;
}

} // namespace nexcomp::models
