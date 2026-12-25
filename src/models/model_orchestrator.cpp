#include "nexcomp/models/model_orchestrator.hpp"
#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <utility>
namespace nexcomp::models {
std::size_t ModelPipeline::input_features() const noexcept { return stages.empty() ? 0 : stages.front().input_features; }
std::size_t ModelPipeline::output_features() const noexcept { return stages.empty() ? 0 : stages.back().output_features; }
ModelPipelineBuilder::ModelPipelineBuilder(const IModelConnector& connector) noexcept : connector_(connector) {}
ModelPipelineBuilder& ModelPipelineBuilder::add_stage(const std::string& model_id) {
 if (model_id.empty()) throw std::invalid_argument("Pipeline stage model ID must not be empty");
 const auto info = connector_.describe(model_id);
 if (info.runtime.state != ModelState::Running) throw std::logic_error("Pipeline models must be connected and Running: " + model_id);
 if (info.runtime.input_shape.size() != 1 || info.runtime.output_shape.size() != 1 || info.runtime.input_shape.front() == 0 || info.runtime.output_shape.front() == 0)
  throw std::invalid_argument("Pipeline supports models with one feature dimension: " + model_id);
 if (std::any_of(stages_.begin(), stages_.end(), [&](const auto& s) { return s.model_id == model_id; }))
  throw std::invalid_argument("A model may appear only once in a pipeline: " + model_id);
 stages_.push_back({model_id, info.runtime.input_shape.front(), info.runtime.output_shape.front()});
 return *this;
}
ModelPipeline ModelPipelineBuilder::build(const std::string& pipeline_id) const {
 if (pipeline_id.empty()) throw std::invalid_argument("Pipeline ID must not be empty");
 if (stages_.empty()) throw std::logic_error("Cannot build an empty model pipeline");
 for (std::size_t i = 1; i < stages_.size(); ++i)
  if (stages_[i - 1].output_features != stages_[i].input_features)
   throw std::invalid_argument("Pipeline feature mismatch between '" + stages_[i - 1].model_id + "' and '" + stages_[i].model_id + "'");
 return {pipeline_id, stages_};
}
void ModelPipelineBuilder::clear() noexcept { stages_.clear(); }
ModelOrchestrator::ModelOrchestrator(IModelConnector& connector) noexcept : connector_(connector) {}
void ModelOrchestrator::register_pipeline(ModelPipeline pipeline) {
 if (pipeline.id.empty() || pipeline.stages.empty()) throw std::invalid_argument("Pipeline ID and stages must not be empty");
 std::unordered_set<std::string> seen;
 for (std::size_t i = 0; i < pipeline.stages.size(); ++i) {
  const auto& stage = pipeline.stages[i];
  if (stage.model_id.empty() || stage.input_features == 0 || stage.output_features == 0) throw std::invalid_argument("Pipeline contains an invalid stage");
  if (!seen.insert(stage.model_id).second) throw std::invalid_argument("Pipeline contains a duplicate model: " + stage.model_id);
  const auto info = connector_.describe(stage.model_id);
  if (info.runtime.state != ModelState::Running || info.runtime.input_shape != std::vector<std::size_t>{stage.input_features} || info.runtime.output_shape != std::vector<std::size_t>{stage.output_features})
   throw std::invalid_argument("Pipeline stage no longer matches connected model: " + stage.model_id);
  if (i > 0 && pipeline.stages[i - 1].output_features != stage.input_features) throw std::invalid_argument("Pipeline contains incompatible adjacent feature dimensions");
 }
 std::lock_guard lock(mutex_);
 if (pipelines_.contains(pipeline.id)) throw std::logic_error("Pipeline is already registered: " + pipeline.id);
 pipelines_.emplace(pipeline.id, std::move(pipeline));
}
bool ModelOrchestrator::unregister_pipeline(const std::string& id) { std::lock_guard lock(mutex_); return pipelines_.erase(id) != 0; }
Tensor ModelOrchestrator::execute(const std::string& id, const Tensor& input) const {
 ModelPipeline pipeline;
 { std::lock_guard lock(mutex_); const auto it = pipelines_.find(id); if (it == pipelines_.end()) throw std::out_of_range("Pipeline is not registered: " + id); pipeline = it->second; }
 if (input.rank() != 2 || input.shape()[1] != pipeline.input_features()) throw std::invalid_argument("Pipeline input must be rank-2 with the configured feature count");
 Tensor current = input;
 for (const auto& stage : pipeline.stages) current = connector_.invoke(stage.model_id, current);
 return current;
}
ModelPipeline ModelOrchestrator::describe(const std::string& id) const {
 std::lock_guard lock(mutex_); const auto it = pipelines_.find(id); if (it == pipelines_.end()) throw std::out_of_range("Pipeline is not registered: " + id); return it->second;
}
std::vector<std::string> ModelOrchestrator::pipelines() const {
 std::lock_guard lock(mutex_); std::vector<std::string> out; out.reserve(pipelines_.size());
 for (const auto& [id, pipeline] : pipelines_) { (void)pipeline; out.push_back(id); }
 std::sort(out.begin(), out.end()); return out;
}
} // namespace nexcomp::models
