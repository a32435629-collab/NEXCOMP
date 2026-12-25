#include "nexcomp/models/model_creation.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace nexcomp::models {
namespace {

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool is_classification(const std::string& task) {
    return lowercase(task).find("classification") != std::string::npos;
}

std::size_t hidden_width(const ModelCreationRequest& request, std::size_t input) {
    if (request.hidden_features != 0) return request.hidden_features;
    if (input > std::numeric_limits<std::size_t>::max() / 2)
        throw std::overflow_error("Automatic hidden layer size overflow");
    return std::max<std::size_t>(8, input * 2);
}

std::unique_ptr<TrainableModel> build_model(const ModelCreationRequest& request,
                                            std::size_t input, std::size_t output,
                                            std::uint32_t seed, std::string& architecture) {
    architecture = request.architecture;
    if (architecture.empty() || lowercase(architecture) == "auto") architecture = "MLP";
    if (lowercase(architecture) == "mlp") {
        architecture = "MLP";
        return std::make_unique<MLP>(input, hidden_width(request, input), output, seed);
    }
    if (lowercase(architecture) == "sequential") {
        architecture = "Sequential";
        ModelBuilder builder(input, seed);
        builder.add_dense(hidden_width(request, input), ActivationKind::ReLU)
               .add_dense(output, ActivationKind::None);
        return std::make_unique<SequentialModel>(builder.build());
    }
    throw std::invalid_argument("Unsupported model architecture: " + request.architecture);
}

void publish_model(const ModelRegistry& registry, const ModelMetadata& metadata,
                   const TrainableModel& model, const std::string& architecture,
                   std::filesystem::path& destination) {
    if (architecture == "MLP") {
        const auto* typed = dynamic_cast<const MLP*>(&model);
        if (!typed) throw std::logic_error("MLP architecture/type mismatch");
        destination = registry.save_mlp(metadata, *typed);
        return;
    }
    const auto* typed = dynamic_cast<const SequentialModel*>(&model);
    if (!typed) throw std::logic_error("Sequential architecture/type mismatch");
    destination = registry.save_sequential(metadata, *typed);
}

} // namespace

AutonomousModelCreator::AutonomousModelCreator(const ModelRegistry& registry) noexcept
    : registry_(registry) {}

ModelCreationReport AutonomousModelCreator::create(const ModelCreationRequest& request,
                                                     const Dataset& dataset) const {
    if (request.metadata.id.empty() || request.metadata.name.empty() ||
        request.metadata.task.empty())
        throw std::invalid_argument("Model metadata requires id, name and task");
    if (request.metadata.version_major == 0 && request.metadata.version_minor == 0 &&
        request.metadata.version_patch == 0)
        throw std::invalid_argument("Model version must not be 0.0.0");
    if (!std::isfinite(request.validation_fraction) || !std::isfinite(request.test_fraction) ||
        request.validation_fraction <= 0.0F || request.test_fraction <= 0.0F ||
        request.validation_fraction + request.test_fraction >= 1.0F)
        throw std::invalid_argument("Validation and test fractions must be positive and sum to less than one");
    if (!std::isfinite(request.minimum_accuracy) || request.minimum_accuracy < 0.0F ||
        request.minimum_accuracy > 1.0F ||
        !std::isfinite(request.maximum_test_loss) || request.maximum_test_loss < 0.0F)
        throw std::invalid_argument("Invalid model quality thresholds");

    const bool classification = is_classification(request.metadata.task);
    if (classification) {
        if (dataset.target_features() != 1 || dataset.size() < 5)
            throw std::invalid_argument("Classification requires at least five samples and one class-index target");
        if (dataset.inputs().rank() != 2)
            throw std::invalid_argument("Classification inputs must be rank-2");
        float max_label = -1.0F;
        for (float label : dataset.targets().values()) {
            if (!std::isfinite(label) || label < 0.0F || std::floor(label) != label)
                throw std::invalid_argument("Classification targets must be non-negative integer class indices");
            max_label = std::max(max_label, label);
        }
        if (max_label < 1.0F)
            throw std::invalid_argument("Classification requires at least two classes");
        if (max_label >= static_cast<float>(std::numeric_limits<std::size_t>::max()))
            throw std::invalid_argument("Classification class count is too large");
    } else if (dataset.size() < 5) {
        throw std::invalid_argument("Model creation requires at least five samples");
    }

    const float train_fraction = 1.0F - request.validation_fraction - request.test_fraction;
    const auto partitions = split_dataset(dataset, train_fraction, request.validation_fraction,
                                          request.test_fraction, request.training.seed);
    const std::size_t output_features = classification
        ? static_cast<std::size_t>(*std::max_element(dataset.targets().values().begin(),
                                                     dataset.targets().values().end())) + 1
        : dataset.target_features();

    std::string architecture;
    auto model = build_model(request, dataset.input_features(), output_features,
                             request.training.seed, architecture);
    ModelMetadata metadata = request.metadata;
    metadata.architecture = architecture;

    Trainer trainer;
    ModelCreationReport report;
    if (classification) {
        report.training = trainer.fit_classifier(*model, partitions.train,
                                                   partitions.validation, request.training);
        report.validation_loss = trainer.evaluate_classification_loss(*model, partitions.validation);
        report.validation_accuracy = trainer.accuracy(*model, partitions.validation);
        report.test_loss = trainer.evaluate_classification_loss(*model, partitions.test);
        report.test_accuracy = trainer.accuracy(*model, partitions.test);
        if (report.validation_accuracy < request.minimum_accuracy) {
            report.rejection_reason = "Validation accuracy " + std::to_string(report.validation_accuracy) +
                " is below the required minimum " + std::to_string(request.minimum_accuracy);
        }
    } else {
        report.training = trainer.fit(*model, partitions.train, request.training);
        report.validation_loss = trainer.evaluate(*model, partitions.validation);
        report.test_loss = trainer.evaluate(*model, partitions.test);
        if (!std::isfinite(report.validation_loss) || report.validation_loss > request.maximum_test_loss) {
            report.rejection_reason = "Validation loss " + std::to_string(report.validation_loss) +
                " exceeds the allowed maximum " + std::to_string(request.maximum_test_loss);
        }
    }

    if (report.rejection_reason.empty()) {
        report.artifact_directory = [&] {
            std::filesystem::path path;
            publish_model(registry_, metadata, *model, architecture, path);
            return path;
        }();
        report.published = true;
    }
    report.model = std::move(model);
    return report;
}

} // namespace nexcomp::models
