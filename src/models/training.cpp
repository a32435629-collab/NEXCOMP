#include "nexcomp/models/training.hpp"

#include <stdexcept>
#include <cmath>
#include <limits>

namespace nexcomp::models {

float TrainingResult::initial_loss() const noexcept {
    return epoch_losses.empty() ? 0.0F : epoch_losses.front();
}
float TrainingResult::final_loss() const noexcept {
    return epoch_losses.empty() ? 0.0F : epoch_losses.back();
}

TrainingResult Trainer::fit(TrainableModel& model, const Dataset& dataset,
                            const TrainingOptions& options) const {
    if (options.epochs == 0 || options.batch_size == 0)
        throw std::invalid_argument("Training epochs and batch size must be positive");
    if (!(options.learning_rate > 0.0F))
        throw std::invalid_argument("Training learning rate must be positive");
    if (model.input_features() != dataset.input_features() ||
        model.output_features() != dataset.target_features())
        throw std::invalid_argument("Model and dataset feature dimensions do not match");

    DataLoader loader(dataset, options.batch_size, options.shuffle, options.seed);
    auto parameters = model.parameters();
    SGD sgd(options.learning_rate);
    Adam adam(options.learning_rate);
    TrainingResult result;
    result.epoch_losses.reserve(options.epochs);

    for (std::size_t epoch = 0; epoch < options.epochs; ++epoch) {
        double total_loss = 0.0;
        std::size_t samples_seen = 0;
        for (const auto& indices : loader.batches(epoch)) {
            auto [batch_inputs, batch_targets] = dataset.batch(indices);
            for (Variable* parameter : parameters) parameter->zero_grad();
            Variable input(std::move(batch_inputs));
            Variable target(std::move(batch_targets));
            auto prediction = model.forward(input);
            auto loss = mean_squared_error(prediction, target);
            const float batch_loss = loss.data()[0];
            loss.backward();
            if (options.optimizer == OptimizerKind::SGD) sgd.step(parameters);
            else adam.step(parameters);
            total_loss += static_cast<double>(batch_loss) * static_cast<double>(indices.size());
            samples_seen += indices.size();
        }
        result.epoch_losses.push_back(static_cast<float>(total_loss / static_cast<double>(samples_seen)));
    }
    return result;
}

TrainingResult Trainer::fit_classifier(TrainableModel& model, const Dataset& training,
                                              const Dataset& validation,
                                              const TrainingOptions& options) const {
    if (options.epochs == 0 || options.batch_size == 0 ||
        !(options.learning_rate > 0.0F) || !std::isfinite(options.learning_rate) ||
        !std::isfinite(options.min_delta) || options.min_delta < 0.0F)
        throw std::invalid_argument("Invalid classification training options");
    if (model.input_features() != training.input_features() ||
        model.input_features() != validation.input_features() ||
        training.target_features() != 1 || validation.target_features() != 1 ||
        model.output_features() < 2)
        throw std::invalid_argument("Classifier and dataset dimensions do not match");
    DataLoader loader(training, options.batch_size, options.shuffle, options.seed);
    auto parameters = model.parameters();
    std::vector<Tensor> best_parameters;
    const auto snapshot = [&]() {
        std::vector<Tensor> values;
        values.reserve(parameters.size());
        for (const Variable* parameter : parameters) values.push_back(parameter->data());
        return values;
    };
    const auto restore = [&](const std::vector<Tensor>& values) {
        for (std::size_t i = 0; i < parameters.size(); ++i) parameters[i]->set_data(values[i]);
    };
    SGD sgd(options.learning_rate);
    Adam adam(options.learning_rate);
    TrainingResult result;
    result.epoch_losses.reserve(options.epochs);
    result.validation_losses.reserve(options.epochs);
    result.validation_accuracies.reserve(options.epochs);
    float best_loss = std::numeric_limits<float>::infinity();
    std::size_t epochs_without_improvement = 0;

    for (std::size_t epoch = 0; epoch < options.epochs; ++epoch) {
        double total_loss = 0.0;
        std::size_t samples_seen = 0;
        for (const auto& indices : loader.batches(epoch)) {
            auto [batch_inputs, batch_targets] = training.batch(indices);
            for (Variable* parameter : parameters) parameter->zero_grad();
            Variable input(std::move(batch_inputs));
            Variable labels(std::move(batch_targets));
            auto logits = model.forward(input);
            auto loss = cross_entropy_loss(logits, labels);
            const float batch_loss = loss.data()[0];
            loss.backward();
            if (options.optimizer == OptimizerKind::SGD) sgd.step(parameters);
            else adam.step(parameters);
            total_loss += static_cast<double>(batch_loss) * indices.size();
            samples_seen += indices.size();
        }
        result.epoch_losses.push_back(static_cast<float>(total_loss / samples_seen));
        const float validation_loss = evaluate_classification_loss(model, validation);
        result.validation_losses.push_back(validation_loss);
        result.validation_accuracies.push_back(accuracy(model, validation));
        result.epochs_trained = epoch + 1;
        if (validation_loss < best_loss - options.min_delta) {
            best_loss = validation_loss;
            best_parameters = snapshot();
            epochs_without_improvement = 0;
        } else {
            ++epochs_without_improvement;
        }
        if (options.early_stopping_patience > 0 &&
            epochs_without_improvement >= options.early_stopping_patience) {
            result.stopped_early = true;
            break;
        }
    }
    if (!best_parameters.empty()) restore(best_parameters);
    return result;
}

float Trainer::evaluate_classification_loss(const TrainableModel& model, const Dataset& dataset,
                                            std::size_t batch_size) const {
    if (batch_size == 0 || model.input_features() != dataset.input_features() ||
        dataset.target_features() != 1 || model.output_features() < 2)
        throw std::invalid_argument("Invalid classification evaluation dimensions or batch size");
    DataLoader loader(dataset, batch_size, false);
    double total = 0.0;
    std::size_t seen = 0;
    for (const auto& indices : loader.batches()) {
        auto [x, y] = dataset.batch(indices);
        Variable input(std::move(x));
        Variable labels(std::move(y));
        const auto loss = cross_entropy_loss(model.forward(input), labels);
        total += static_cast<double>(loss.data()[0]) * indices.size();
        seen += indices.size();
    }
    return static_cast<float>(total / seen);
}

float Trainer::accuracy(const TrainableModel& model, const Dataset& dataset, std::size_t batch_size) const {
    if (batch_size == 0 || model.input_features() != dataset.input_features() ||
        dataset.target_features() != 1 || model.output_features() < 2)
        throw std::invalid_argument("Invalid classification accuracy dimensions or batch size");
    DataLoader loader(dataset, batch_size, false);
    std::size_t correct = 0, seen = 0;
    for (const auto& indices : loader.batches()) {
        auto [x, y] = dataset.batch(indices);
        Variable input(std::move(x));
        const auto logits = model.forward(input).data();
        for (std::size_t row = 0; row < indices.size(); ++row) {
            const float raw = y.at(row, 0);
            if (!std::isfinite(raw) || raw < 0.0F ||
                raw >= static_cast<float>(model.output_features()) || std::floor(raw) != raw)
                throw std::invalid_argument("Classification labels must be valid integer class indices");
            std::size_t predicted = 0;
            for (std::size_t col = 1; col < model.output_features(); ++col)
                if (logits.at(row, col) > logits.at(row, predicted)) predicted = col;
            if (predicted == static_cast<std::size_t>(raw)) ++correct;
            ++seen;
        }
    }
    return static_cast<float>(correct) / static_cast<float>(seen);
}

float Trainer::evaluate(const TrainableModel& model, const Dataset& dataset, std::size_t batch_size) const {
    if (batch_size == 0) throw std::invalid_argument("Evaluation batch size must be positive");
    if (model.input_features() != dataset.input_features() ||
        model.output_features() != dataset.target_features())
        throw std::invalid_argument("Model and dataset feature dimensions do not match");
    DataLoader loader(dataset, batch_size, false);
    double total_loss = 0.0;
    std::size_t samples_seen = 0;
    for (const auto& indices : loader.batches()) {
        auto [batch_inputs, batch_targets] = dataset.batch(indices);
        Variable input(std::move(batch_inputs));
        Variable target(std::move(batch_targets));
        const auto prediction = model.forward(input);
        const auto loss = mean_squared_error(prediction, target);
        total_loss += static_cast<double>(loss.data()[0]) * static_cast<double>(indices.size());
        samples_seen += indices.size();
    }
    return static_cast<float>(total_loss / static_cast<double>(samples_seen));
}

} // namespace nexcomp::models
