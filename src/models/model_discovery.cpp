#include "nexcomp/models/model_discovery.hpp"
#include <algorithm>
#include <cctype>
#include <stdexcept>
namespace nexcomp::models {
namespace {
std::string normalize(std::string value) {
 std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
 return value;
}
}
AutoModelDiscovery::AutoModelDiscovery(const ModelRegistry& registry) noexcept : registry_(registry) {}
ModelCapabilityReport AutoModelDiscovery::discover(const ModelCapabilityRequest& request) const {
 if (request.task.empty()) throw std::invalid_argument("Capability task must not be empty");
 if (request.architecture.empty() && request.input_features == 0 && request.output_features == 0) {
  // A task-only request is valid and searches every registered architecture and shape.
 }
 ModelCapabilityReport report;
 report.request = request;
 report.suggested_architectures = {"MLP", "Sequential"};
 const auto wanted_task = normalize(request.task);
 for (const auto& id : registry_.model_ids()) {
  for (const auto& version : registry_.versions(id)) {
   try {
    auto metadata = registry_.read_metadata(id, version);
    if (normalize(metadata.task) != wanted_task) continue;
    std::size_t input = 0, output = 0;
    if (metadata.architecture == "MLP") {
     auto loaded = registry_.load_mlp(id, version);
     input = loaded.model->input_features();
     output = loaded.model->output_features();
    } else if (metadata.architecture == "Sequential") {
     auto loaded = registry_.load_sequential(id, version);
     input = loaded.model->input_features();
     output = loaded.model->output_features();
    } else {
     continue;
    }
    if (!request.architecture.empty() && normalize(metadata.architecture) != normalize(request.architecture)) continue;
    if (request.input_features && input != request.input_features) continue;
    if (request.output_features && output != request.output_features) continue;
    report.matches.push_back({std::move(metadata), version, input, output});
   } catch (const std::exception&) {
    // A corrupt or unsupported artifact is not advertised as an available capability.
   }
  }
 }
 std::sort(report.matches.begin(), report.matches.end(), [](const auto& a, const auto& b) {
  if (a.metadata.id != b.metadata.id) return a.metadata.id < b.metadata.id;
  return a.version < b.version;
 });
 report.satisfied = !report.matches.empty();
 if (!report.satisfied) {
  report.gap = "No registered native model satisfies task '" + request.task + "'";
  if (!request.architecture.empty()) report.gap += ", architecture '" + request.architecture + "'";
  if (request.input_features) report.gap += ", input_features=" + std::to_string(request.input_features);
  if (request.output_features) report.gap += ", output_features=" + std::to_string(request.output_features);
  report.gap += ". Create and train a compatible MLP or Sequential model, then publish it to ModelRegistry.";
 } else {
  report.gap.clear();
 }
 return report;
}
} // namespace nexcomp::models
