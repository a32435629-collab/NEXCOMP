#include "nexcomp/models/tensor.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace nexcomp::models {

std::size_t Tensor::element_count(const std::vector<std::size_t>& shape) {
    if (shape.empty()) throw std::invalid_argument("Tensor shape cannot be empty");
    std::size_t count = 1;
    for (const auto dimension : shape) {
        if (dimension == 0) throw std::invalid_argument("Tensor dimensions must be non-zero");
        if (count > std::numeric_limits<std::size_t>::max() / dimension)
            throw std::overflow_error("Tensor element count overflow");
        count *= dimension;
    }
    return count;
}

Tensor::Tensor(std::vector<std::size_t> shape, float value)
    : shape_(std::move(shape)), values_(element_count(shape_), value) {}

Tensor::Tensor(std::vector<std::size_t> shape, std::vector<float> values)
    : shape_(std::move(shape)), values_(std::move(values)) {
    if (values_.size() != element_count(shape_))
        throw std::invalid_argument("Tensor data size does not match shape");
}

Tensor::Tensor(std::initializer_list<std::size_t> shape,
               std::initializer_list<float> values)
    : Tensor(std::vector<std::size_t>(shape), std::vector<float>(values)) {}

float& Tensor::operator[](std::size_t index) { return values_.at(index); }
const float& Tensor::operator[](std::size_t index) const { return values_.at(index); }

float& Tensor::at(std::size_t row, std::size_t column) {
    if (rank() != 2) throw std::invalid_argument("Matrix indexing requires rank 2");
    if (row >= shape_[0] || column >= shape_[1]) throw std::out_of_range("Tensor index out of range");
    return values_[row * shape_[1] + column];
}

const float& Tensor::at(std::size_t row, std::size_t column) const {
    if (rank() != 2) throw std::invalid_argument("Matrix indexing requires rank 2");
    if (row >= shape_[0] || column >= shape_[1]) throw std::out_of_range("Tensor index out of range");
    return values_[row * shape_[1] + column];
}

Tensor Tensor::reshaped(std::vector<std::size_t> new_shape) const {
    if (element_count(new_shape) != size())
        throw std::invalid_argument("Reshape must preserve the element count");
    return Tensor(std::move(new_shape), values_);
}

namespace {
void require_same_shape(const Tensor& left, const Tensor& right) {
    if (left.shape() != right.shape())
        throw std::invalid_argument("Tensor operation requires identical shapes");
}
}

Tensor add(const Tensor& left, const Tensor& right) {
    require_same_shape(left, right);
    Tensor result(left.shape(), 0.0F);
    for (std::size_t i = 0; i < left.size(); ++i) result[i] = left[i] + right[i];
    return result;
}

Tensor subtract(const Tensor& left, const Tensor& right) {
    require_same_shape(left, right);
    Tensor result(left.shape(), 0.0F);
    for (std::size_t i = 0; i < left.size(); ++i) result[i] = left[i] - right[i];
    return result;
}

Tensor hadamard(const Tensor& left, const Tensor& right) {
    require_same_shape(left, right);
    Tensor result(left.shape(), 0.0F);
    for (std::size_t i = 0; i < left.size(); ++i) result[i] = left[i] * right[i];
    return result;
}

Tensor matmul(const Tensor& left, const Tensor& right) {
    if (left.rank() != 2 || right.rank() != 2)
        throw std::invalid_argument("Matrix multiplication requires rank-2 tensors");
    if (left.shape()[1] != right.shape()[0])
        throw std::invalid_argument("Matrix multiplication dimensions do not match");

    Tensor result({left.shape()[0], right.shape()[1]}, 0.0F);
    for (std::size_t row = 0; row < left.shape()[0]; ++row) {
        for (std::size_t inner = 0; inner < left.shape()[1]; ++inner) {
            const float value = left.at(row, inner);
            for (std::size_t column = 0; column < right.shape()[1]; ++column)
                result.at(row, column) += value * right.at(inner, column);
        }
    }
    return result;
}

Tensor transpose(const Tensor& input) {
    if (input.rank() != 2) throw std::invalid_argument("Transpose currently requires rank 2");
    Tensor result({input.shape()[1], input.shape()[0]}, 0.0F);
    for (std::size_t row = 0; row < input.shape()[0]; ++row)
        for (std::size_t column = 0; column < input.shape()[1]; ++column)
            result.at(column, row) = input.at(row, column);
    return result;
}

Tensor relu(const Tensor& input) {
    Tensor result(input.shape(), 0.0F);
    for (std::size_t i = 0; i < input.size(); ++i)
        result[i] = std::max(0.0F, input[i]);
    return result;
}

Tensor sigmoid(const Tensor& input) {
    Tensor result(input.shape(), 0.0F);
    for (std::size_t i = 0; i < input.size(); ++i)
        result[i] = 1.0F / (1.0F + std::exp(-input[i]));
    return result;
}

} // namespace nexcomp::models
