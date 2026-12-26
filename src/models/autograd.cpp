#include "nexcomp/models/autograd.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace nexcomp::models {

struct AutogradNode {
    Tensor value;
    Tensor gradient;
    bool requires_gradient{false};
    bool has_gradient{false};
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> parents;
};

namespace {
void accumulate(const std::shared_ptr<AutogradNode>& node, const Tensor& gradient) {
    if (!node->requires_gradient) return;
    if (node->value.shape() != gradient.shape())
        throw std::invalid_argument("Autograd gradient shape mismatch");
    if (!node->has_gradient) {
        node->gradient = gradient;
        node->has_gradient = true;
    } else {
        node->gradient = add(node->gradient, gradient);
    }
}

std::shared_ptr<AutogradNode> make_node(
    Tensor value, bool requires_gradient,
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> parents = {}) {
    auto node = std::make_shared<AutogradNode>();
    node->value = std::move(value);
    node->requires_gradient = requires_gradient;
    node->parents = std::move(parents);
    return node;
}
}

Variable::Variable(Tensor value, bool requires_grad)
    : node_(make_node(std::move(value), requires_grad)) {}

Variable::Variable(std::shared_ptr<AutogradNode> node) : node_(std::move(node)) {}

const Tensor& Variable::data() const {
    if (!node_) throw std::invalid_argument("Autograd variable is empty");
    return node_->value;
}

const Tensor& Variable::grad() const {
    if (!node_) throw std::invalid_argument("Autograd variable is empty");
    if (!node_->has_gradient) throw std::logic_error("Gradient is not available");
    return node_->gradient;
}

bool Variable::requires_grad() const noexcept {
    return node_ && node_->requires_gradient;
}

bool Variable::has_grad() const noexcept {
    return node_ && node_->has_gradient;
}

void Variable::zero_grad() {
    if (!node_) throw std::invalid_argument("Autograd variable is empty");
    node_->has_gradient = false;
    node_->gradient = Tensor{};
}

void Variable::set_data(Tensor value) {
    if (!node_) throw std::invalid_argument("Autograd variable is empty");
    if (value.shape() != node_->value.shape())
        throw std::invalid_argument("Parameter update cannot change tensor shape");
    node_->value = std::move(value);
}

void Variable::backward() {
    if (!node_) throw std::invalid_argument("Autograd variable is empty");
    if (node_->value.size() != 1)
        throw std::invalid_argument("backward() without a seed requires a scalar output");
    backward(Tensor({1}, {1.0F}));
}

void Variable::backward(const Tensor& gradient) {
    if (!node_) throw std::invalid_argument("Autograd variable is empty");
    if (gradient.shape() != node_->value.shape())
        throw std::invalid_argument("Initial gradient shape does not match output");

    std::vector<std::shared_ptr<AutogradNode>> order;
    std::vector<std::shared_ptr<AutogradNode>> visited;
    std::function<void(const std::shared_ptr<AutogradNode>&)> visit =
        [&](const std::shared_ptr<AutogradNode>& current) {
            if (std::find(visited.begin(), visited.end(), current) != visited.end()) return;
            visited.push_back(current);
            for (const auto& edge : current->parents) visit(edge.first);
            order.push_back(current);
        };
    visit(node_);

    // Keep this backward pass separate from persistent .grad() values. Parameter
    // gradients accumulate between calls, but stale intermediate gradients must
    // never be propagated again by a later call to backward().
    std::unordered_map<AutogradNode*, Tensor> pass_gradients;
    pass_gradients.emplace(node_.get(), gradient);

    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        const auto& current = *it;
        const auto current_gradient = pass_gradients.find(current.get());
        if (current_gradient == pass_gradients.end()) continue;

        accumulate(current, current_gradient->second);

        for (const auto& edge : current->parents) {
            Tensor propagated = edge.second(current_gradient->second);
            const auto parent = pass_gradients.find(edge.first.get());
            if (parent == pass_gradients.end())
                pass_gradients.emplace(edge.first.get(), std::move(propagated));
            else
                parent->second = add(parent->second, propagated);
        }
    }
}

Variable add(const Variable& left, const Variable& right) {
    if (!left.node_ || !right.node_) throw std::invalid_argument("Autograd variable is empty");
    const bool track = left.node_->requires_gradient || right.node_->requires_gradient;
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (left.node_->requires_gradient)
        edges.emplace_back(left.node_, [](const Tensor& g) { return g; });
    if (right.node_->requires_gradient)
        edges.emplace_back(right.node_, [](const Tensor& g) { return g; });
    return Variable(make_node(nexcomp::models::add(left.data(), right.data()), track, std::move(edges)));
}

Variable multiply(const Variable& left, const Variable& right) {
    if (!left.node_ || !right.node_) throw std::invalid_argument("Autograd variable is empty");
    const Tensor a = left.data(), b = right.data();
    const bool track = left.node_->requires_gradient || right.node_->requires_gradient;
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (left.node_->requires_gradient)
        edges.emplace_back(left.node_, [b](const Tensor& g) { return hadamard(g, b); });
    if (right.node_->requires_gradient)
        edges.emplace_back(right.node_, [a](const Tensor& g) { return hadamard(g, a); });
    return Variable(make_node(hadamard(a, b), track, std::move(edges)));
}

Variable matmul(const Variable& left, const Variable& right) {
    if (!left.node_ || !right.node_) throw std::invalid_argument("Autograd variable is empty");
    const Tensor a = left.data(), b = right.data();
    const bool track = left.node_->requires_gradient || right.node_->requires_gradient;
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (left.node_->requires_gradient)
        edges.emplace_back(left.node_, [b](const Tensor& g) { return nexcomp::models::matmul(g, transpose(b)); });
    if (right.node_->requires_gradient)
        edges.emplace_back(right.node_, [a](const Tensor& g) { return nexcomp::models::matmul(transpose(a), g); });
    return Variable(make_node(nexcomp::models::matmul(a, b), track, std::move(edges)));
}

Variable relu(const Variable& input) {
    if (!input.node_) throw std::invalid_argument("Autograd variable is empty");
    const Tensor source = input.data();
    Tensor output = nexcomp::models::relu(source);
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (input.node_->requires_gradient) {
        edges.emplace_back(input.node_, [source](const Tensor& g) {
            Tensor result(source.shape(), 0.0F);
            for (std::size_t i = 0; i < source.size(); ++i)
                result[i] = source[i] > 0.0F ? g[i] : 0.0F;
            return result;
        });
    }
    return Variable(make_node(std::move(output), input.node_->requires_gradient, std::move(edges)));
}


Variable sigmoid(const Variable& input) {
    if (!input.node_) throw std::invalid_argument("Autograd variable is empty");
    Tensor output(input.data().shape(), 0.0F);
    for (std::size_t i = 0; i < output.size(); ++i) {
        const float value = input.data()[i];
        output[i] = value >= 0.0F
            ? 1.0F / (1.0F + std::exp(-value))
            : std::exp(value) / (1.0F + std::exp(value));
    }
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (input.node_->requires_gradient) {
        edges.emplace_back(input.node_, [output](const Tensor& gradient) {
            Tensor result(output.shape(), 0.0F);
            for (std::size_t i = 0; i < output.size(); ++i)
                result[i] = gradient[i] * output[i] * (1.0F - output[i]);
            return result;
        });
    }
    return Variable(make_node(std::move(output), input.node_->requires_gradient, std::move(edges)));
}

Variable tanh(const Variable& input) {
    if (!input.node_) throw std::invalid_argument("Autograd variable is empty");
    Tensor output(input.data().shape(), 0.0F);
    for (std::size_t i = 0; i < output.size(); ++i) output[i] = std::tanh(input.data()[i]);
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (input.node_->requires_gradient) {
        edges.emplace_back(input.node_, [output](const Tensor& gradient) {
            Tensor result(output.shape(), 0.0F);
            for (std::size_t i = 0; i < output.size(); ++i)
                result[i] = gradient[i] * (1.0F - output[i] * output[i]);
            return result;
        });
    }
    return Variable(make_node(std::move(output), input.node_->requires_gradient, std::move(edges)));
}

Variable add_bias(const Variable& input, const Variable& bias) {
    if (!input.node_ || !bias.node_) throw std::invalid_argument("Autograd variable is empty");
    const Tensor& x = input.data();
    const Tensor& b = bias.data();
    if (x.rank() != 2 || b.rank() != 1 || x.shape()[1] != b.shape()[0])
        throw std::invalid_argument("add_bias expects [batch, features] and [features]");
    Tensor output(x.shape(), 0.0F);
    for (std::size_t row = 0; row < x.shape()[0]; ++row)
        for (std::size_t col = 0; col < x.shape()[1]; ++col)
            output.at(row, col) = x.at(row, col) + b[col];
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (input.node_->requires_gradient)
        edges.emplace_back(input.node_, [](const Tensor& g) { return g; });
    if (bias.node_->requires_gradient) {
        const std::size_t rows = x.shape()[0], columns = x.shape()[1];
        edges.emplace_back(bias.node_, [rows, columns](const Tensor& g) {
            Tensor result({columns}, 0.0F);
            for (std::size_t row = 0; row < rows; ++row)
                for (std::size_t col = 0; col < columns; ++col)
                    result[col] += g.at(row, col);
            return result;
        });
    }
    return Variable(make_node(std::move(output),
        input.node_->requires_gradient || bias.node_->requires_gradient, std::move(edges)));
}

Variable softmax(const Variable& input) {
    if (!input.node_) throw std::invalid_argument("Autograd variable is empty");
    const Tensor& source = input.data();
    if (source.rank() != 1 && source.rank() != 2)
        throw std::invalid_argument("softmax expects a vector or a rank-2 batch");
    const std::size_t rows = source.rank() == 1 ? 1 : source.shape()[0];
    const std::size_t columns = source.shape().back();
    Tensor output(source.shape(), 0.0F);
    for (std::size_t row = 0; row < rows; ++row) {
        float maximum = -std::numeric_limits<float>::infinity();
        for (std::size_t col = 0; col < columns; ++col) {
            const float value = source.rank() == 1 ? source[col] : source.at(row, col);
            maximum = std::max(maximum, value);
        }
        float denominator = 0.0F;
        for (std::size_t col = 0; col < columns; ++col) {
            const float value = source.rank() == 1 ? source[col] : source.at(row, col);
            const float exponent = std::exp(value - maximum);
            if (source.rank() == 1) output[col] = exponent;
            else output.at(row, col) = exponent;
            denominator += exponent;
        }
        for (std::size_t col = 0; col < columns; ++col) {
            if (source.rank() == 1) output[col] /= denominator;
            else output.at(row, col) /= denominator;
        }
    }
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (input.node_->requires_gradient) {
        edges.emplace_back(input.node_, [output, rows, columns](const Tensor& gradient) {
            Tensor result(output.shape(), 0.0F);
            for (std::size_t row = 0; row < rows; ++row) {
                float dot = 0.0F;
                for (std::size_t col = 0; col < columns; ++col) {
                    const float y = output.rank() == 1 ? output[col] : output.at(row, col);
                    const float g = gradient.rank() == 1 ? gradient[col] : gradient.at(row, col);
                    dot += y * g;
                }
                for (std::size_t col = 0; col < columns; ++col) {
                    const float y = output.rank() == 1 ? output[col] : output.at(row, col);
                    const float g = gradient.rank() == 1 ? gradient[col] : gradient.at(row, col);
                    if (output.rank() == 1) result[col] = y * (g - dot);
                    else result.at(row, col) = y * (g - dot);
                }
            }
            return result;
        });
    }
    return Variable(make_node(std::move(output), input.node_->requires_gradient, std::move(edges)));
}

Variable cross_entropy_loss(const Variable& logits, const Variable& class_indices) {
    if (!logits.node_ || !class_indices.node_)
        throw std::invalid_argument("Cross-entropy variable is empty");
    const Tensor& scores = logits.data();
    const Tensor& labels = class_indices.data();
    if (scores.rank() != 2 || labels.rank() != 2 ||
        labels.shape()[0] != scores.shape()[0] || labels.shape()[1] != 1 ||
        scores.shape()[0] == 0 || scores.shape()[1] < 2)
        throw std::invalid_argument("Cross-entropy expects logits [batch, classes] and labels [batch, 1]");
    const std::size_t rows = scores.shape()[0], columns = scores.shape()[1];
    Tensor gradient(scores.shape(), 0.0F);
    double total_loss = 0.0;
    for (std::size_t row = 0; row < rows; ++row) {
        const float raw_label = labels.at(row, 0);
        if (!std::isfinite(raw_label) || raw_label < 0.0F ||
            raw_label >= static_cast<float>(columns) || std::floor(raw_label) != raw_label)
            throw std::invalid_argument("Cross-entropy class index is out of range or not an integer");
        const auto label = static_cast<std::size_t>(raw_label);
        float maximum = -std::numeric_limits<float>::infinity();
        for (std::size_t col = 0; col < columns; ++col) {
            const float score = scores.at(row, col);
            if (!std::isfinite(score))
                throw std::invalid_argument("Cross-entropy logits must be finite");
            maximum = std::max(maximum, score);
        }
        double exp_sum = 0.0;
        for (std::size_t col = 0; col < columns; ++col)
            exp_sum += std::exp(static_cast<double>(scores.at(row, col)) - static_cast<double>(maximum));
        const double log_partition = static_cast<double>(maximum) + std::log(exp_sum);
        total_loss += log_partition - static_cast<double>(scores.at(row, label));
        for (std::size_t col = 0; col < columns; ++col) {
            const double probability = std::exp(static_cast<double>(scores.at(row, col)) - log_partition);
            gradient.at(row, col) = static_cast<float>(
                (probability - (col == label ? 1.0 : 0.0)) / static_cast<double>(rows));
        }
    }
    const bool track = logits.node_->requires_gradient;
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (track) {
        edges.emplace_back(logits.node_, [gradient](const Tensor& seed) {
            Tensor result = gradient;
            const float scale = seed[0];
            for (float& value : result.values()) value *= scale;
            return result;
        });
    }
    return Variable(make_node(Tensor({1}, {static_cast<float>(total_loss / rows)}),
                              track, std::move(edges)));
}

Variable mean_squared_error(const Variable& prediction, const Variable& target) {
    if (!prediction.node_ || !target.node_) throw std::invalid_argument("Autograd variable is empty");
    const Tensor difference = subtract(prediction.data(), target.data());
    float sum = 0.0F;
    for (float value : difference.values()) sum += value * value;
    const float inverse_count = 1.0F / static_cast<float>(difference.size());
    Tensor loss({1}, {sum * inverse_count});
    const bool track = prediction.node_->requires_gradient || target.node_->requires_gradient;
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> edges;
    if (prediction.node_->requires_gradient)
        edges.emplace_back(prediction.node_, [difference, inverse_count](const Tensor& g) {
            Tensor result(difference.shape(), 0.0F);
            for (std::size_t i = 0; i < difference.size(); ++i)
                result[i] = 2.0F * difference[i] * inverse_count * g[0];
            return result;
        });
    if (target.node_->requires_gradient)
        edges.emplace_back(target.node_, [difference, inverse_count](const Tensor& g) {
            Tensor result(difference.shape(), 0.0F);
            for (std::size_t i = 0; i < difference.size(); ++i)
                result[i] = -2.0F * difference[i] * inverse_count * g[0];
            return result;
        });
    return Variable(make_node(std::move(loss), track, std::move(edges)));
}

SGD::SGD(float learning_rate) : learning_rate_(learning_rate) {
    if (!(learning_rate > 0.0F) || !std::isfinite(learning_rate))
        throw std::invalid_argument("SGD learning rate must be finite and positive");
}

void SGD::step(const std::vector<Variable*>& parameters) const {
    for (Variable* parameter : parameters) {
        if (!parameter || !parameter->requires_grad() || !parameter->has_grad()) continue;
        Tensor updated = parameter->data();
        const Tensor& gradient = parameter->grad();
        for (std::size_t i = 0; i < updated.size(); ++i)
            updated[i] -= learning_rate_ * gradient[i];
        parameter->set_data(std::move(updated));
    }
}

Adam::Adam(float learning_rate, float beta1, float beta2, float epsilon)
    : learning_rate_(learning_rate), beta1_(beta1), beta2_(beta2), epsilon_(epsilon) {
    if (!(learning_rate > 0.0F) || !std::isfinite(learning_rate) ||
        beta1 < 0.0F || beta1 >= 1.0F || beta2 < 0.0F || beta2 >= 1.0F ||
        !(epsilon > 0.0F) || !std::isfinite(epsilon))
        throw std::invalid_argument("Invalid Adam hyperparameters");
}

void Adam::reset() noexcept {
    step_ = 0;
    states_.clear();
}

void Adam::step(const std::vector<Variable*>& parameters) {
    if (states_.size() < parameters.size()) states_.resize(parameters.size());
    ++step_;
    const float correction1 = 1.0F - std::pow(beta1_, static_cast<float>(step_));
    const float correction2 = 1.0F - std::pow(beta2_, static_cast<float>(step_));
    for (std::size_t p = 0; p < parameters.size(); ++p) {
        Variable* parameter = parameters[p];
        if (!parameter || !parameter->requires_grad() || !parameter->has_grad()) continue;
        const Tensor& gradient = parameter->grad();
        auto& state = states_[p];
        if (state.first.empty()) {
            state.first = Tensor(parameter->data().shape(), 0.0F);
            state.second = Tensor(parameter->data().shape(), 0.0F);
        }
        if (state.first.shape() != parameter->data().shape())
            throw std::invalid_argument("Adam parameter shape changed; call reset()");
        Tensor updated = parameter->data();
        for (std::size_t i = 0; i < updated.size(); ++i) {
            state.first[i] = beta1_ * state.first[i] + (1.0F - beta1_) * gradient[i];
            state.second[i] = beta2_ * state.second[i] +
                (1.0F - beta2_) * gradient[i] * gradient[i];
            const float first_hat = state.first[i] / correction1;
            const float second_hat = state.second[i] / correction2;
            updated[i] -= learning_rate_ * first_hat / (std::sqrt(second_hat) + epsilon_);
        }
        parameter->set_data(std::move(updated));
    }
}

} // namespace nexcomp::models
