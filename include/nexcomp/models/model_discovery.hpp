#pragma once
#include "nexcomp/models/model_registry.hpp"
#include <cstddef>
#include <string>
#include <vector>
namespace nexcomp::models {
struct ModelCapabilityRequest {
 std::string task;
 std::string architecture;
 std::size_t input_features{0};
 std::size_t output_features{0};
};
struct DiscoveredModel {
 ModelMetadata metadata;
 std::string version;
 std::size_t input_features{0};
 std::size_t output_features{0};
};
struct ModelCapabilityReport {
 ModelCapabilityRequest request;
 bool satisfied{false};
 std::vector<DiscoveredModel> matches;
 std::vector<std::string> suggested_architectures;
 std::string gap;
};
class AutoModelDiscovery {
public:
 explicit AutoModelDiscovery(const ModelRegistry& registry) noexcept;
 [[nodiscard]] ModelCapabilityReport discover(const ModelCapabilityRequest& request) const;
private:
 const ModelRegistry& registry_;
};
} // namespace nexcomp::models
