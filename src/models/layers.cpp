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

} // namespace nexcomp::models
