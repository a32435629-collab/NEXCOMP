#include "nexcomp/models/model_benchmark.hpp"
#include "nexcomp/models/model_creation.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <vector>

using namespace nexcomp::models;

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_model_benchmark_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    ModelRegistry registry(root);

    std::vector<float> x, y;
    for (int i = 0; i < 100; ++i) {
        const float value = -1.0F + 2.0F * static_cast<float>(i) / 99.0F;
        x.push_back(value);
        x.push_back(value * 0.25F);
        y.push_back(value >= 0.0F ? 1.0F : 0.0F);
    }
    Dataset dataset(Tensor({100, 2}, std::move(x)), Tensor({100, 1}, std::move(y)));

    ModelCreationRequest request;
    request.metadata.id = "benchmark_classifier";
    request.metadata.name = "Benchmark classifier";
    request.metadata.task = "classification";
    request.metadata.version_major = 1;
    request.metadata.version_minor = 0;
    request.metadata.version_patch = 0;
    request.architecture = "MLP";
    request.hidden_features = 12;
    request.minimum_accuracy = 0.0F;
    request.training.epochs = 100;
    request.training.batch_size = 10;
    request.training.seed = 19;
    request.training.early_stopping_patience = 12;
    AutonomousModelCreator creator(registry);
    const auto created = creator.create(request, dataset);
    assert(created.published);
    const auto versions = registry.versions("benchmark_classifier");
    assert(versions.size() == 1);

    std::vector<float> holdout_x, holdout_y;
    for (int i = 0; i < 40; ++i) {
        const float value = -0.975F + 1.95F * static_cast<float>(i) / 39.0F;
        holdout_x.push_back(value);
        holdout_x.push_back(value * 0.25F);
        holdout_y.push_back(value >= 0.0F ? 1.0F : 0.0F);
    }
    Dataset holdout(Tensor({40, 2}, std::move(holdout_x)),
                    Tensor({40, 1}, std::move(holdout_y)));

    ModelBenchmarkEngine benchmark(registry);
    const auto measured = benchmark.evaluate("benchmark_classifier", versions.front(),
                                               holdout, BenchmarkTask::Classification);
    assert(measured.valid);
    assert(measured.accuracy.has_value());
    assert(std::isfinite(measured.loss));
    assert(measured.samples == holdout.size());

    const auto comparison = benchmark.compare_versions(
        "benchmark_classifier", holdout, BenchmarkTask::Classification);
    assert(comparison.evaluated == 1);
    assert(comparison.best_result.has_value());
    assert(comparison.results[*comparison.best_result].version == versions.front());

    bool rejected = false;
    try {
        (void)benchmark.compare_versions("benchmark_classifier", dataset,
                                         BenchmarkTask::Classification, 0);
    } catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);

    std::filesystem::remove_all(root, ec);
    return 0;
}
