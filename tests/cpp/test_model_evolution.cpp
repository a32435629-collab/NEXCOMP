#include "nexcomp/models/model_evolution.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace nexcomp::models;

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_model_evolution_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    ModelRegistry registry(root / "registry");

    std::vector<float> train_x, train_y, holdout_x, holdout_y;
    for (int i = 0; i < 120; ++i) {
        const float v = -1.0F + 2.0F * static_cast<float>(i) / 119.0F;
        train_x.push_back(v); train_x.push_back(v * 0.3F);
        train_y.push_back(v >= 0.0F ? 1.0F : 0.0F);
    }
    for (int i = 0; i < 40; ++i) {
        const float v = -0.975F + 1.95F * static_cast<float>(i) / 39.0F;
        holdout_x.push_back(v); holdout_x.push_back(v * 0.3F);
        holdout_y.push_back(v >= 0.0F ? 1.0F : 0.0F);
    }
    Dataset training(Tensor({120, 2}, std::move(train_x)), Tensor({120, 1}, std::move(train_y)));
    Dataset holdout(Tensor({40, 2}, std::move(holdout_x)), Tensor({40, 1}, std::move(holdout_y)));

    ModelCreationRequest request;
    request.metadata.id = "evolved_classifier";
    request.metadata.name = "Evolved classifier";
    request.metadata.task = "classification";
    request.metadata.version_major = 1;
    request.metadata.version_minor = 0;
    request.metadata.version_patch = 0;
    request.minimum_accuracy = 0.75F;
    request.training.epochs = 100;
    request.training.batch_size = 12;
    request.training.seed = 41;
    request.training.early_stopping_patience = 12;

    ModelEvolutionOptions options;
    options.generations = 3;
    options.maximum_trials_per_generation = 8;
    options.maximum_total_trials = 24;
    options.history_file = root / "history" / "evolution.tsv";
    options.initial_search.architectures = {"MLP"};
    options.initial_search.hidden_features = {8, 16};
    options.initial_search.learning_rates = {0.005F, 0.01F};
    options.initial_search.optimizers = {OptimizerKind::Adam};
    options.initial_search.maximum_trials = 4;

    ModelEvolutionEngine engine(registry);
    const auto report = engine.evolve(request, training, holdout,
                                      BenchmarkTask::Classification, options);
    assert(report.published);
    assert(report.best_generation.has_value());
    assert(report.final_benchmark.has_value());
    assert(report.final_benchmark->valid);
    assert(report.generations.size() >= 1);
    assert(report.generations.size() <= options.generations);
    assert(registry.versions("evolved_classifier").size() >= 1);
    assert(std::filesystem::exists(options.history_file));

    std::ifstream history(options.history_file);
    std::string contents((std::istreambuf_iterator<char>(history)),
                         std::istreambuf_iterator<char>());
    assert(contents.find("generation\tversion") != std::string::npos);
    assert(contents.find(report.best_version) != std::string::npos);

    ModelEvolutionOptions invalid = options;
    invalid.generations = 9;
    bool rejected = false;
    try {
        (void)engine.evolve(request, training, holdout, BenchmarkTask::Classification, invalid);
    } catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);

    ModelCreationRequest impossible = request;
    impossible.metadata.id = "no_publish_evolution";
    impossible.minimum_accuracy = 1.0F;
    impossible.training.epochs = 1;
    ModelEvolutionOptions no_publish = options;
    no_publish.generations = 1;
    no_publish.history_file.clear();
    const auto failed = engine.evolve(impossible, training, holdout,
                                      BenchmarkTask::Classification, no_publish);
    assert(!failed.published);
    assert(!failed.best_generation.has_value());
    assert(registry.versions("no_publish_evolution").empty());

    std::filesystem::remove_all(root, ec);
    return 0;
}
