#include "nexcomp/models/model_connector.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace nexcomp::models {

ModelConnector::ModelConnector(const ModelRegistry& registry) noexcept
    : runtime_(registry) {}

ModelConnectionInfo ModelConnector::connect(
    const std::string& model_id, const std::string& version) {
    if (model_id.empty() || version.empty())
        throw std::invalid_argument("Model ID and version must not be empty");

    std::lock_guard lock(mutex_);
    if (versions_.contains(model_id))
        throw std::logic_error("Model is already connected: " + model_id);

    // Roll back the loaded runtime instance if startup fails.
    runtime_.load(model_id, version);
    try {
        runtime_.start(model_id);
        const auto info = ModelConnectionInfo{
            model_id, version, runtime_.describe(model_id)};
        versions_.emplace(model_id, version);
        return info;
    } catch (...) {
        (void)runtime_.unload(model_id);
        throw;
    }
}

bool ModelConnector::disconnect(const std::string& model_id) {
    std::lock_guard lock(mutex_);
    const auto it = versions_.find(model_id);
    if (it == versions_.end()) return false;

    (void)runtime_.unload(model_id);
    versions_.erase(it);
    return true;
}

Tensor ModelConnector::invoke(
    const std::string& model_id, const Tensor& input) {
    std::lock_guard lock(mutex_);
    if (!versions_.contains(model_id))
        throw std::out_of_range("Model is not connected: " + model_id);
    return runtime_.infer(model_id, input);
}

ModelConnectionInfo ModelConnector::describe(const std::string& model_id) const {
    std::lock_guard lock(mutex_);
    const auto it = versions_.find(model_id);
    if (it == versions_.end())
        throw std::out_of_range("Model is not connected: " + model_id);
    return {model_id, it->second, runtime_.describe(model_id)};
}

std::vector<std::string> ModelConnector::connections() const {
    std::lock_guard lock(mutex_);
    std::vector<std::string> result;
    result.reserve(versions_.size());
    for (const auto& [id, version] : versions_) {
        (void)version;
        result.push_back(id);
    }
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace nexcomp::models
