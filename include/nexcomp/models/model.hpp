#pragma once

#include "nexcomp/models/tensor.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nexcomp::models {

struct ModelMetadata {
    std::string id;
    std::string name;
    std::string task;
    std::string architecture;
    std::uint32_t version_major{0};
    std::uint32_t version_minor{1};
    std::uint32_t version_patch{0};
};

enum class ModelState {
    Created,
    Ready,
    Running,
    Stopped,
    Failed
};

// Every native or adapted model is exposed through this inference contract.
// Training, persistence and lifecycle control are added by their own interfaces.
class IModel {
public:
    virtual ~IModel() = default;
    [[nodiscard]] virtual const ModelMetadata& metadata() const noexcept = 0;
    [[nodiscard]] virtual const std::vector<std::size_t>& input_shape() const noexcept = 0;
    [[nodiscard]] virtual const std::vector<std::size_t>& output_shape() const noexcept = 0;
    [[nodiscard]] virtual ModelState state() const noexcept = 0;
    virtual void load() = 0;
    virtual void stop() noexcept = 0;
    [[nodiscard]] virtual Tensor infer(const Tensor& input) = 0;
};

} // namespace nexcomp::models
