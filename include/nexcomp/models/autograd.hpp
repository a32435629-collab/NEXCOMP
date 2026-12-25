#pragma once

#include "nexcomp/models/tensor.hpp"

#include <memory>
#include <vector>

namespace nexcomp::models {

struct AutogradNode;

class Variable {
public:
    Variable() = default;
    explicit Variable(Tensor value, bool requires_grad = false);

    [[nodiscard]] const Tensor& data() const;
    [[nodiscard]] const Tensor& grad() const;
    [[nodiscard]] bool requires_grad() const noexcept;
    [[nodiscard]] bool has_grad() const noexcept;
    void zero_grad();
    void set_data(Tensor value);
    void backward();
    void backward(const Tensor& gradient);

private:
    explicit Variable(std::shared_ptr<AutogradNode> node);
    std::shared_ptr<AutogradNode> node_;
    friend Variable add(const Variable&, const Variable&);
    friend Variable multiply(const Variable&, const Variable&);
    friend Variable matmul(const Variable&, const Variable&);
    friend Variable relu(const Variable&);
    friend Variable sigmoid(const Variable&);
    friend Variable tanh(const Variable&);
    friend Variable add_bias(const Variable&, const Variable&);
    friend Variable softmax(const Variable&);
    friend Variable mean_squared_error(const Variable&, const Variable&);
    friend Variable cross_entropy_loss(const Variable&, const Variable&);
};

[[nodiscard]] Variable add(const Variable& left, const Variable& right);
[[nodiscard]] Variable multiply(const Variable& left, const Variable& right);
[[nodiscard]] Variable matmul(const Variable& left, const Variable& right);
[[nodiscard]] Variable relu(const Variable& input);
[[nodiscard]] Variable sigmoid(const Variable& input);
[[nodiscard]] Variable tanh(const Variable& input);
[[nodiscard]] Variable add_bias(const Variable& input, const Variable& bias);
[[nodiscard]] Variable softmax(const Variable& input);
[[nodiscard]] Variable mean_squared_error(const Variable& prediction, const Variable& target);
[[nodiscard]] Variable cross_entropy_loss(const Variable& logits, const Variable& class_indices);

class SGD {
public:
    explicit SGD(float learning_rate);
    void step(const std::vector<Variable*>& parameters) const;
private:
    float learning_rate_;
};

class Adam {
public:
    explicit Adam(float learning_rate = 0.001F, float beta1 = 0.9F,
                  float beta2 = 0.999F, float epsilon = 1.0e-8F);
    void step(const std::vector<Variable*>& parameters);
    void reset() noexcept;
private:
    struct State { Tensor first; Tensor second; };
    float learning_rate_;
    float beta1_;
    float beta2_;
    float epsilon_;
    std::size_t step_{0};
    std::vector<State> states_;
};

} // namespace nexcomp::models
