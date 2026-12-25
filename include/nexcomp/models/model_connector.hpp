#pragma once

#include "nexcomp/models/model_runtime.hpp"

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace nexcomp::models {

// Public connection descriptor returned to NEXCOMP subsystems.
struct ModelConnectionInfo {
    std::string model_id;
    std::string version;
    RuntimeModelInfo runtime;
};

// Stable facade between NEXCOMP subsystems and the selected model runtime.
// A connection is keyed by model ID; only one version of an ID may be active.
class IModelConnector {
public:
    virtual ~IModelConnector() = default;

    [[nodiscard]] virtual ModelConnectionInfo connect(
        const std::string& model_id, const std::string& version) = 0;
    [[nodiscard]] virtual bool disconnect(const std::string& model_id) = 0;
    [[nodiscard]] virtual Tensor invoke(
        const std::string& model_id, const Tensor& input) = 0;
    [[nodiscard]] virtual ModelConnectionInfo describe(
        const std::string& model_id) const = 0;
    [[nodiscard]] virtual std::vector<std::string> connections() const = 0;
};

class ModelConnector final : public IModelConnector {
public:
    explicit ModelConnector(const ModelRegistry& registry) noexcept;

    [[nodiscard]] ModelConnectionInfo connect(
        const std::string& model_id, const std::string& version) override;
    [[nodiscard]] bool disconnect(const std::string& model_id) override;
    [[nodiscard]] Tensor invoke(
        const std::string& model_id, const Tensor& input) override;
    [[nodiscard]] ModelConnectionInfo describe(
        const std::string& model_id) const override;
    [[nodiscard]] std::vector<std::string> connections() const override;

private:
    mutable std::mutex mutex_;
    ModelRuntime runtime_;
    std::unordered_map<std::string, std::string> versions_;
};

} // namespace nexcomp::models
