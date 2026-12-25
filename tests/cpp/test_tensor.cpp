#include "nexcomp/models/tensor.hpp"

#include <cassert>
#include <cmath>
#include <stdexcept>

using nexcomp::models::Tensor;

int main() {
    const Tensor left({2, 3}, {1, 2, 3, 4, 5, 6});
    const Tensor right({3, 2}, {7, 8, 9, 10, 11, 12});

    const auto product = nexcomp::models::matmul(left, right);
    assert(product.shape() == std::vector<std::size_t>({2, 2}));
    assert(product.at(0, 0) == 58.0F);
    assert(product.at(0, 1) == 64.0F);
    assert(product.at(1, 0) == 139.0F);
    assert(product.at(1, 1) == 154.0F);

    const auto transposed = nexcomp::models::transpose(left);
    assert(transposed.shape() == std::vector<std::size_t>({3, 2}));
    assert(transposed.at(2, 1) == 6.0F);

    const Tensor other({2, 3}, {6, 5, 4, 3, 2, 1});
    const auto sum = nexcomp::models::add(left, other);
    assert(sum[0] == 7.0F && sum[5] == 7.0F);
    const auto difference = nexcomp::models::subtract(left, other);
    assert(difference[0] == -5.0F);
    const auto productwise = nexcomp::models::hadamard(left, other);
    assert(productwise[2] == 12.0F);

    const Tensor activations({1, 4}, {-2.0F, -1.0F, 0.0F, 2.0F});
    const auto rectified = nexcomp::models::relu(activations);
    assert(rectified[0] == 0.0F && rectified[3] == 2.0F);
    const auto probabilities = nexcomp::models::sigmoid(activations);
    assert(std::abs(probabilities[2] - 0.5F) < 1e-6F);

    const auto reshaped = left.reshaped({3, 2});
    assert(reshaped.at(2, 1) == 6.0F);

    bool shape_error = false;
    try { (void)nexcomp::models::add(left, Tensor({3, 2}, 1.0F)); }
    catch (const std::invalid_argument&) { shape_error = true; }
    assert(shape_error);

    bool matmul_error = false;
    try { (void)nexcomp::models::matmul(left, Tensor({4, 2}, 1.0F)); }
    catch (const std::invalid_argument&) { matmul_error = true; }
    assert(matmul_error);

    bool data_error = false;
    try { (void)Tensor({2, 2}, {1.0F, 2.0F}); }
    catch (const std::invalid_argument&) { data_error = true; }
    assert(data_error);

    return 0;
}
