#include "nexcomp/models/training.hpp"

#include <stdexcept>

namespace nexcomp::models {

float TrainingResult::initial_loss() const noexcept {
    return epoch_losses.empty() ? 0.0F : epoch_losses.front();
}
float TrainingResult::final_loss() const noexcept {
    return epoch_losses.empty() ? 0.0F : epoch_losses.back();
}

TrainingResult Trainer::fit(MLP& model, const Dataset& dataset,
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

float Trainer::evaluate(const MLP& model, const Dataset& dataset, std::size_t batch_size) const {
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
