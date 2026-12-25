#include "nexcomp/models/model_evolution.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace nexcomp::models {
namespace {

std::string version_string(const ModelMetadata& metadata) {
    return std::to_string(metadata.version_major) + "." +
        std::to_string(metadata.version_minor) + "." +
        std::to_string(metadata.version_patch);
}

std::string clean_field(std::string value) {
    for (char& ch : value) if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
    return value;
}

const TrainingTrialResult* selected_trial(const AutonomousTrainingReport& report) {
    if (!report.selected_trial || *report.selected_trial >= report.trials.size()) return nullptr;
    return &report.trials[*report.selected_trial];
}

TrainingSearchSpace mutate_search(const TrainingTrialResult& best,
                                  std::size_t maximum_trials) {
    TrainingSearchSpace next;
    next.architectures = {best.architecture,
        best.architecture == "MLP" ? "Sequential" : "MLP"};
    const auto half_width = std::max<std::size_t>(1, best.hidden_features / 2);
    const auto double_width = best.hidden_features > 32768
        ? 65536 : best.hidden_features * 2;
    next.hidden_features = {half_width, best.hidden_features, double_width};
    const float low_rate = std::max(0.000001F, best.learning_rate * 0.5F);
    const float high_rate = std::min(1.0F, best.learning_rate * 2.0F);
    next.learning_rates = {low_rate, best.learning_rate, high_rate};
    next.optimizers = {best.optimizer,
        best.optimizer == OptimizerKind::Adam ? OptimizerKind::SGD : OptimizerKind::Adam};
    next.maximum_trials = maximum_trials;
    return next;
}

void append_history(const std::filesystem::path& path,
                    const ModelEvolutionGeneration& generation) {
    if (path.empty()) return;
    if (!path.parent_path().empty())
        std::filesystem::create_directories(path.parent_path());
    const bool needs_header = !std::filesystem::exists(path) ||
        std::filesystem::file_size(path) == 0;
    std::ofstream stream(path, std::ios::app);
    if (!stream) throw std::runtime_error("Unable to open model evolution history file");
    if (needs_header)
        stream << "generation\tversion\ttrials\tselected_trial\tarchitecture\thidden_features\tlearning_rate\toptimizer\tvalidation_loss\tpublished\tdiagnostic\n";
    stream << generation.generation << '\t' << generation.model_version << '\t'
        << generation.trials << '\t' << generation.selected_trial << '\t'
        << generation.architecture << '\t' << generation.hidden_features << '\t'
        << generation.learning_rate << '\t'
        << (generation.optimizer == OptimizerKind::Adam ? "Adam" : "SGD") << '\t'
        << generation.validation_loss << '\t'
        << (generation.published ? "true" : "false") << '\t'
        << clean_field(generation.diagnostic) << '\n';
    if (!stream) throw std::runtime_error("Unable to persist model evolution history");
}

} // namespace

ModelEvolutionEngine::ModelEvolutionEngine(const ModelRegistry& registry) noexcept
    : registry_(registry) {}

ModelEvolutionReport ModelEvolutionEngine::evolve(
    const ModelCreationRequest& request, const Dataset& training_data,
    const Dataset& holdout, BenchmarkTask task,
    const ModelEvolutionOptions& options) const {
    if (options.generations == 0 || options.generations > 8)
        throw std::invalid_argument("Evolution generations must be in [1, 8]");
    if (options.maximum_trials_per_generation == 0 ||
        options.maximum_trials_per_generation > 64 ||
        options.maximum_total_trials == 0 || options.maximum_total_trials > 256)
        throw std::invalid_argument("Evolution trial limits exceed configured safety bounds");
    if (holdout.size() == 0)
        throw std::invalid_argument("Evolution requires a non-empty independent holdout dataset");
    if (request.metadata.version_patch >
        std::numeric_limits<std::uint32_t>::max() - options.generations)
        throw std::overflow_error("Model version patch would overflow");

    ModelEvolutionReport report;
    TrainingSearchSpace search = options.initial_search;
    search.maximum_trials = std::min(search.maximum_trials,
                                     options.maximum_trials_per_generation);
    std::size_t total_trials = 0;
    const TrainingTrialResult* previous_best = nullptr;
    TrainingTrialResult previous_best_storage{};
    bool have_previous = false;

    for (std::size_t generation_index = 0;
         generation_index < options.generations && total_trials < options.maximum_total_trials;
         ++generation_index) {
        if (have_previous) {
            const auto remaining = options.maximum_total_trials - total_trials;
            search = mutate_search(previous_best_storage,
                std::min(options.maximum_trials_per_generation, remaining));
        } else {
            search.maximum_trials = std::min(search.maximum_trials,
                options.maximum_total_trials - total_trials);
        }

        ModelCreationRequest generation_request = request;
        generation_request.metadata.version_patch =
            request.metadata.version_patch + static_cast<std::uint32_t>(generation_index);
        const auto version = version_string(generation_request.metadata);

        ModelEvolutionGeneration generation;
        generation.generation = generation_index;
        generation.model_version = version;

        try {
            AutonomousTrainingEngine trainer(registry_);
            const auto trained = trainer.train(generation_request, training_data, search);
            generation.trials = trained.trials.size();
            total_trials += generation.trials;
            generation.published = trained.published;
            generation.diagnostic = trained.diagnostics.empty()
                ? std::string{} : trained.diagnostics.front();

            const auto* winner = selected_trial(trained);
            if (winner && trained.published) {
                generation.selected_trial = winner->index;
                generation.architecture = winner->architecture;
                generation.hidden_features = winner->hidden_features;
                generation.learning_rate = winner->learning_rate;
                generation.optimizer = winner->optimizer;
                generation.validation_loss = winner->validation_loss;
                if (!report.best_generation ||
                    generation.validation_loss < report.best_validation_loss) {
                    report.best_generation = generation_index;
                    report.best_version = version;
                    report.best_validation_loss = generation.validation_loss;
                }
                previous_best_storage = *winner;
                previous_best = &previous_best_storage;
                have_previous = true;
            } else if (generation.diagnostic.empty()) {
                generation.diagnostic = "No candidate passed the quality gate.";
            }
        } catch (const std::exception& error) {
            generation.diagnostic = error.what();
        }

        append_history(options.history_file, generation);
        report.generations.push_back(std::move(generation));
        if (!have_previous) break;
        (void)previous_best;
    }

    if (!report.best_generation) {
        report.diagnostics.emplace_back("No generation produced a model that passed the quality gate.");
        return report;
    }

    ModelBenchmarkEngine benchmark(registry_);
    try {
        auto result = benchmark.evaluate(request.metadata.id, report.best_version, holdout, task);
        if (result.valid) {
            report.final_benchmark = std::move(result);
            report.published = true;
        } else {
            report.diagnostics.emplace_back("Best model failed final holdout evaluation: " +
                                            result.diagnostic);
        }
    } catch (const std::exception& error) {
        report.diagnostics.emplace_back(std::string("Final holdout evaluation failed: ") + error.what());
    }
    return report;
}

} // namespace nexcomp::models
