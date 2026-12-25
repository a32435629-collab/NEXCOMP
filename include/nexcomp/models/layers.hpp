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

class TrainableModel {
public:
    virtual ~TrainableModel() = default;
    [[nodiscard]] virtual Variable forward(const Variable& input) const = 0;
    [[nodiscard]] virtual std::vector<Variable*> parameters() noexcept = 0;
    [[nodiscard]] virtual std::vector<const Variable*> parameters() const noexcept = 0;
    [[nodiscard]] virtual std::size_t input_features() const noexcept = 0;
    [[nodiscard]] virtual std::size_t output_features() const noexcept = 0;
};

class MLP final : public TrainableModel {
public:
    MLP(std::size_t input_features, std::size_t hidden_features,
        std::size_t output_features, std::uint32_t seed = 1);
    [[nodiscard]] Variable forward(const Variable& input) const override;
    [[nodiscard]] std::vector<Variable*> parameters() noexcept override;
    [[nodiscard]] std::vector<const Variable*> parameters() const noexcept override;
    [[nodiscard]] std::size_t input_features() const noexcept override;
    [[nodiscard]] std::size_t output_features() const noexcept override;
    [[nodiscard]] std::size_t hidden_features() const noexcept { return hidden_.output_features(); }
private:
    Linear hidden_;
    Linear output_;
};

enum class ActivationKind { None, ReLU, Sigmoid, Tanh, Softmax };

struct DenseLayerConfig {
    std::size_t units{0};
    ActivationKind activation{ActivationKind::ReLU};
};

class SequentialModel final : public TrainableModel {
public:
    SequentialModel(std::size_t input_features, const std::vector<DenseLayerConfig>& layers,
                    std::uint32_t seed = 1);
    [[nodiscard]] Variable forward(const Variable& input) const override;
    [[nodiscard]] std::vector<Variable*> parameters() noexcept override;
    [[nodiscard]] std::vector<const Variable*> parameters() const noexcept override;
    [[nodiscard]] std::size_t input_features() const noexcept override { return input_features_; }
    [[nodiscard]] std::size_t output_features() const noexcept override { return output_features_; }
    [[nodiscard]] std::size_t layer_count() const noexcept { return layers_.size(); }
    [[nodiscard]] const std::vector<DenseLayerConfig>& configuration() const noexcept { return config_; }
private:
    std::size_t input_features_;
    std::size_t output_features_;
    std::vector<DenseLayerConfig> config_;
    std::vector<Linear> layers_;
};

class ModelBuilder {
public:
    explicit ModelBuilder(std::size_t input_features, std::uint32_t seed = 1);
    ModelBuilder& add_dense(std::size_t units, ActivationKind activation = ActivationKind::ReLU);
    [[nodiscard]] SequentialModel build() const;
    [[nodiscard]] std::size_t input_features() const noexcept { return input_features_; }
    [[nodiscard]] const std::vector<DenseLayerConfig>& layers() const noexcept { return layers_; }
private:
    std::size_t input_features_;
    std::uint32_t seed_;
    std::vector<DenseLayerConfig> layers_;
};

} // namespace nexcomp::models
