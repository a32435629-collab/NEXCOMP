#include "nexcomp/models/autograd.hpp"

#include <cassert>
#include <cmath>
#include <stdexcept>
#include <vector>

using namespace nexcomp::models;

int main() {
    // d((w*x + b)^2)/dw and /db for a one-element tensor.
    Variable w(Tensor({1}, {2.0F}), true);
    Variable b(Tensor({1}, {0.5F}), true);
    Variable x(Tensor({1}, {3.0F}));
    Variable target(Tensor({1}, {6.0F}));

    auto prediction = add(multiply(w, x), b);
    auto loss = mean_squared_error(prediction, target);
    assert(std::abs(loss.data()[0] - 0.25F) < 1.0e-6F);
    loss.backward();
    assert(std::abs(w.grad()[0] - 3.0F) < 1.0e-5F);
    assert(std::abs(b.grad()[0] - 1.0F) < 1.0e-5F);

    // Matrix multiplication gradients.
    Variable a(Tensor({1, 2}, {2.0F, 3.0F}), true);
    Variable m(Tensor({2, 1}, {4.0F, 5.0F}), true);
    auto product = matmul(a, m);
    product.backward(Tensor({1, 1}, {1.0F}));
    assert(std::abs(a.grad()[0] - 4.0F) < 1.0e-6F);
    assert(std::abs(a.grad()[1] - 5.0F) < 1.0e-6F);
    assert(std::abs(m.grad()[0] - 2.0F) < 1.0e-6F);
    assert(std::abs(m.grad()[1] - 3.0F) < 1.0e-6F);

    // ReLU derivative is zero for non-positive values.
    Variable activations(Tensor({1, 3}, {-1.0F, 0.0F, 2.0F}), true);
    auto activated = relu(activations);
    activated.backward(Tensor({1, 3}, {1.0F, 1.0F, 1.0F}));
    assert(activations.grad()[0] == 0.0F);
    assert(activations.grad()[1] == 0.0F);
    assert(activations.grad()[2] == 1.0F);

    // A native training loop: learn y = 2*x + 1 using SGD.
    Variable slope(Tensor({1}, {0.0F}), true);
    Variable bias(Tensor({1}, {0.0F}), true);
    Variable input(Tensor({1}, {2.0F}));
    Variable expected(Tensor({1}, {5.0F}));
    SGD optimizer(0.05F);
    const std::vector<Variable*> parameters{&slope, &bias};
    float initial_loss = 0.0F;
    float final_loss = 0.0F;
    for (int epoch = 0; epoch < 250; ++epoch) {
        slope.zero_grad();
        bias.zero_grad();
        auto output = add(multiply(slope, input), bias);
        auto batch_loss = mean_squared_error(output, expected);
        if (epoch == 0) initial_loss = batch_loss.data()[0];
        batch_loss.backward();
        optimizer.step(parameters);
        final_loss = batch_loss.data()[0];
    }
    assert(final_loss < initial_loss * 1.0e-4F);
    assert(std::abs(slope.data()[0] - 2.0F) < 0.02F);
    assert(std::abs(bias.data()[0] - 1.0F) < 0.02F);

    // Adam must perform a finite parameter update.
    Variable adam_parameter(Tensor({1}, {0.0F}), true);
    Variable adam_target(Tensor({1}, {3.0F}));
    Adam adam(0.05F);
    for (int i = 0; i < 20; ++i) {
        adam_parameter.zero_grad();
        auto adam_loss = mean_squared_error(adam_parameter, adam_target);
        adam_loss.backward();
        adam.step({&adam_parameter});
    }
    assert(std::isfinite(adam_parameter.data()[0]));
    assert(adam_parameter.data()[0] > 0.0F);

    // Repeated backward() accumulates leaf gradients once per pass.
    // Intermediate node gradients from previous passes are not re-propagated.
    Variable repeated_weight(Tensor({1}, {2.0F}), true);
    Variable repeated_input(Tensor({1}, {3.0F}));
    auto repeated_output = multiply(repeated_weight, repeated_input);
    repeated_output.backward();
    assert(std::abs(repeated_weight.grad()[0] - 3.0F) < 1.0e-6F);
    repeated_output.backward();
    assert(std::abs(repeated_weight.grad()[0] - 6.0F) < 1.0e-6F);

    // A shared parent receives the sum of both branches in each pass.
    Variable shared_weight(Tensor({1}, {2.0F}), true);
    Variable shared_input(Tensor({1}, {3.0F}));
    auto shared_left = multiply(shared_weight, shared_input);
    auto shared_right = multiply(shared_weight, shared_input);
    auto shared_output = add(shared_left, shared_right);
    shared_output.backward();
    assert(std::abs(shared_weight.grad()[0] - 6.0F) < 1.0e-6F);
    shared_output.backward();
    assert(std::abs(shared_weight.grad()[0] - 12.0F) < 1.0e-6F);

    bool scalar_error = false;
    try {
        Variable non_scalar(Tensor({2}, {1.0F, 2.0F}), true);
        non_scalar.backward();
    } catch (const std::invalid_argument&) { scalar_error = true; }
    assert(scalar_error);

    return 0;
}
