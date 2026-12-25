#pragma once

#include "nexcomp/models/model.hpp"
#include "nexcomp/models/model_registry.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace nexcomp::models {

// Owns loaded model instances and provides a single inference/lifecycle API.
struct RuntimeModelInfo {
    ModelMetadata metadata;
    std::vector<std::size_t> input_shape;
    std::vector<std::size_t> output_shape;
    ModelState state{ModelState::Created};
};

class ModelRuntime {
public:
    explicit ModelRuntime(const ModelRegistry& registry) noexcept;

    // Loads a persisted native model into memory. Supported architectures:
    // MLP and Sequential. The returned model starts in Ready state.
    void load(const std::string& model_id, const std::string& version);
    void start(const std::string& model_id);
    void stop(const std::string& model_id) noexcept;
    [[nodiscard]] bool unload(const std::string& model_id) noexcept;

    [[nodiscard]] Tensor infer(const std::string& model_id, const Tensor& input);
    [[nodiscard]] ModelState state(const std::string& model_id) const;
    [[nodiscard]] RuntimeModelInfo describe(const std::string& model_id) const;
    [[nodiscard]] std::vector<std::string> loaded_models() const;

private:
    const ModelRegistry& registry_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::unique_ptr<IModel>> models_;
};

} // namespace nexcomp::models
