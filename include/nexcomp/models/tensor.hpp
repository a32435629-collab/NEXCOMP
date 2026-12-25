#pragma once

#include <cstddef>
#include <initializer_list>
#include <span>
#include <vector>

namespace nexcomp::models {

// Dense, row-major CPU tensor. The first implementation deliberately keeps
// storage and execution deterministic and dependency-free.
class Tensor {
public:
    Tensor() = default;
    explicit Tensor(std::vector<std::size_t> shape, float value = 0.0F);
    Tensor(std::vector<std::size_t> shape, std::vector<float> values);
    Tensor(std::initializer_list<std::size_t> shape, std::initializer_list<float> values);

    [[nodiscard]] const std::vector<std::size_t>& shape() const noexcept { return shape_; }
    [[nodiscard]] std::size_t rank() const noexcept { return shape_.size(); }
    [[nodiscard]] std::size_t size() const noexcept { return values_.size(); }
    [[nodiscard]] bool empty() const noexcept { return values_.empty(); }
    [[nodiscard]] std::span<const float> values() const noexcept { return values_; }
    [[nodiscard]] std::span<float> values() noexcept { return values_; }

    float& operator[](std::size_t index);
    const float& operator[](std::size_t index) const;
    float& at(std::size_t row, std::size_t column);
    const float& at(std::size_t row, std::size_t column) const;

    [[nodiscard]] Tensor reshaped(std::vector<std::size_t> new_shape) const;

private:
    std::vector<std::size_t> shape_;
    std::vector<float> values_;
    [[nodiscard]] static std::size_t element_count(const std::vector<std::size_t>& shape);
};

[[nodiscard]] Tensor add(const Tensor& left, const Tensor& right);
[[nodiscard]] Tensor subtract(const Tensor& left, const Tensor& right);
[[nodiscard]] Tensor hadamard(const Tensor& left, const Tensor& right);
[[nodiscard]] Tensor matmul(const Tensor& left, const Tensor& right);
[[nodiscard]] Tensor transpose(const Tensor& input);
[[nodiscard]] Tensor relu(const Tensor& input);
[[nodiscard]] Tensor sigmoid(const Tensor& input);

} // namespace nexcomp::models
