#include "nexcomp/models/layers.hpp"

#include <cmath>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace nexcomp::models {

Linear::Linear(std::size_t input_features, std::size_t output_features, std::uint32_t seed)
    : input_features_(input_features), output_features_(output_features),
      weights_(Tensor({input_features, output_features}, 0.0F), true),
      bias_(Tensor({output_features}, 0.0F), true) {
    if (input_features == 0 || output_features == 0)
        throw std::invalid_argument("Linear dimensions must be positive");
    std::mt19937 generator(seed);
    const float limit = std::sqrt(6.0F / static_cast<float>(input_features + output_features));
    std::uniform_real_distribution<float> distribution(-limit, limit);
    std::vector<float> values(input_features_ * output_features_);
    for (float& value : values) value = distribution(generator);
    weights_.set_data(Tensor({input_features_, output_features_}, std::move(values)));
}

Variable Linear::forward(const Variable& input) const {
    if (input.data().rank() != 2 || input.data().shape()[1] != input_features_)
        throw std::invalid_argument("Linear input must have shape [batch, input_features]");
    return add_bias(matmul(input, weights_), bias_);
}

std::vector<Variable*> Linear::parameters() noexcept { return {&weights_, &bias_}; }

std::vector<const Variable*> Linear::parameters() const noexcept {
    return {&weights_, &bias_};
}

MLP::MLP(std::size_t input_features, std::size_t hidden_features,
         std::size_t output_features, std::uint32_t seed)
    : hidden_(input_features, hidden_features, seed),
      output_(hidden_features, output_features, seed + 1U) {}

Variable MLP::forward(const Variable& input) const {
    return output_.forward(relu(hidden_.forward(input)));
}

std::vector<Variable*> MLP::parameters() noexcept {
    auto result = hidden_.parameters();
    auto output_parameters = output_.parameters();
    result.insert(result.end(), output_parameters.begin(), output_parameters.end());
    return result;
}

std::vector<const Variable*> MLP::parameters() const noexcept {
    auto result = hidden_.parameters();
    auto output_parameters = output_.parameters();
    result.insert(result.end(), output_parameters.begin(), output_parameters.end());
    return result;
}

std::size_t MLP::input_features() const noexcept { return hidden_.input_features(); }
std::size_t MLP::output_features() const noexcept { return output_.output_features(); }

SequentialModel::SequentialModel(std::size_t input_features,
                                 const std::vector<DenseLayerConfig>& layers,
                                 std::uint32_t seed)
    : input_features_(input_features), output_features_(input_features), config_(layers) {
    if (input_features == 0) throw std::invalid_argument("Model input size must be positive");
    if (layers.empty()) throw std::invalid_argument("Sequential model requires at least one dense layer");
    std::size_t previous = input_features;
    layers_.reserve(layers.size());
    for (std::size_t i = 0; i < layers.size(); ++i) {
        if (layers[i].units == 0) throw std::invalid_argument("Dense layer size must be positive");
        switch (layers[i].activation) {
        case ActivationKind::None:
        case ActivationKind::ReLU:
        case ActivationKind::Sigmoid:
        case ActivationKind::Tanh:
        case ActivationKind::Softmax: break;
        default: throw std::invalid_argument("Unknown activation kind");
        }
        layers_.emplace_back(previous, layers[i].units, seed + static_cast<std::uint32_t>(i));
        previous = layers[i].units;
    }
    output_features_ = previous;
}

Variable SequentialModel::forward(const Variable& input) const {
    if (input.data().rank() != 2 || input.data().shape()[1] != input_features_)
        throw std::invalid_argument("Sequential model input must have shape [batch, input_features]");
    Variable value = input;
    for (std::size_t i = 0; i < layers_.size(); ++i) {
        value = layers_[i].forward(value);
        switch (config_[i].activation) {
        case ActivationKind::None: break;
        case ActivationKind::ReLU: value = relu(value); break;
        case ActivationKind::Sigmoid: value = sigmoid(value); break;
        case ActivationKind::Tanh: value = tanh(value); break;
        case ActivationKind::Softmax: value = softmax(value); break;
        default: throw std::logic_error("Invalid activation in built model");
        }
    }
    return value;
}

std::vector<Variable*> SequentialModel::parameters() noexcept {
    std::vector<Variable*> result;
    for (auto& layer : layers_) {
        auto values = layer.parameters();
        result.insert(result.end(), values.begin(), values.end());
    }
    return result;
}

std::vector<const Variable*> SequentialModel::parameters() const noexcept {
    std::vector<const Variable*> result;
    for (const auto& layer : layers_) {
        auto values = layer.parameters();
        result.insert(result.end(), values.begin(), values.end());
    }
    return result;
}

ModelBuilder::ModelBuilder(std::size_t input_features, std::uint32_t seed)
    : input_features_(input_features), seed_(seed) {
    if (input_features == 0) throw std::invalid_argument("Model input size must be positive");
}

ModelBuilder& ModelBuilder::add_dense(std::size_t units, ActivationKind activation) {
    if (units == 0) throw std::invalid_argument("Dense layer size must be positive");
    switch (activation) {
    case ActivationKind::None:
    case ActivationKind::ReLU:
    case ActivationKind::Sigmoid:
    case ActivationKind::Tanh:
    case ActivationKind::Softmax: break;
    default: throw std::invalid_argument("Unknown activation kind");
    }
    layers_.push_back({units, activation});
    return *this;
}

SequentialModel ModelBuilder::build() const {
    return SequentialModel(input_features_, layers_, seed_);
}

} // namespace nexcomp::models
