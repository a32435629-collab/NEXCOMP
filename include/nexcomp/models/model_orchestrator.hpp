#pragma once
#include "nexcomp/models/model_connector.hpp"
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
namespace nexcomp::models {
struct ModelPipelineStage { std::string model_id; std::size_t input_features{0}; std::size_t output_features{0}; };
struct ModelPipeline {
 std::string id;
 std::vector<ModelPipelineStage> stages;
 [[nodiscard]] std::size_t input_features() const noexcept;
 [[nodiscard]] std::size_t output_features() const noexcept;
};
class ModelPipelineBuilder {
public:
 explicit ModelPipelineBuilder(const IModelConnector& connector) noexcept;
 ModelPipelineBuilder& add_stage(const std::string& model_id);
 [[nodiscard]] ModelPipeline build(const std::string& pipeline_id) const;
 void clear() noexcept;
private:
 const IModelConnector& connector_;
 std::vector<ModelPipelineStage> stages_;
};
class ModelOrchestrator {
public:
 explicit ModelOrchestrator(IModelConnector& connector) noexcept;
 void register_pipeline(ModelPipeline pipeline);
 [[nodiscard]] bool unregister_pipeline(const std::string& pipeline_id);
 [[nodiscard]] Tensor execute(const std::string& pipeline_id, const Tensor& input) const;
 [[nodiscard]] ModelPipeline describe(const std::string& pipeline_id) const;
 [[nodiscard]] std::vector<std::string> pipelines() const;
private:
 IModelConnector& connector_;
 mutable std::mutex mutex_;
 std::unordered_map<std::string, ModelPipeline> pipelines_;
};
} // namespace nexcomp::models
