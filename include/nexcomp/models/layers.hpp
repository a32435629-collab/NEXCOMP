#pragma once

#include "nexcomp/models/autograd.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexcomp::models {

class Linear {
public:
    Linear(std::size_t input_features, std::size_t output_features, std::uint32_t seed = 1);
    [[nodiscard]] Variable forward(const Variable& input) const;
    [[nodiscard]] std::vector<Variable*> parameters() noexcept;
    [[nodiscard]] std::vector<const Variable*> parameters() const noexcept;
    [[nodiscard]] std::size_t input_features() const noexcept { return input_features_; }
    [[nodiscard]] std::size_t output_features() const noexcept { return output_features_; }
private:
    std::size_t input_features_;
    std::size_t output_features_;
    Variable weights_;
    Variable bias_;
};

class MLP {
public:
    MLP(std::size_t input_features, std::size_t hidden_features,
        std::size_t output_features, std::uint32_t seed = 1);
    [[nodiscard]] Variable forward(const Variable& input) const;
    [[nodiscard]] std::vector<Variable*> parameters() noexcept;
    [[nodiscard]] std::vector<const Variable*> parameters() const noexcept;
    [[nodiscard]] std::size_t input_features() const noexcept;
    [[nodiscard]] std::size_t output_features() const noexcept;
    [[nodiscard]] std::size_t hidden_features() const noexcept { return hidden_.output_features(); }
private:
    Linear hidden_;
    Linear output_;
};

} // namespace nexcomp::models
