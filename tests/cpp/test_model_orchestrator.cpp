#include "nexcomp/models/model_orchestrator.hpp"
#include "nexcomp/models/layers.hpp"
#include <cassert>
#include <filesystem>
#include <stdexcept>
using namespace nexcomp::models;
int main() {
 const auto root = std::filesystem::temp_directory_path() / "nexcomp_model_orchestrator_test";
 std::error_code ec; std::filesystem::remove_all(root, ec);
 ModelRegistry registry(root);
 auto save = [&](const std::string& id, std::size_t in, std::size_t hidden, std::size_t out, unsigned seed) {
  MLP model(in, hidden, out, seed); ModelMetadata m; m.id=id; m.name=id; m.task="test"; m.architecture="MLP"; m.version_major=1; m.version_minor=0; m.version_patch=0; (void)registry.save_mlp(m, model);
 };
 save("pipeline_first", 2, 4, 3, 11); save("pipeline_second", 3, 5, 1, 12); save("pipeline_incompatible", 4, 3, 2, 13);
 ModelConnector connector(registry);
 (void)connector.connect("pipeline_first","1.0.0"); (void)connector.connect("pipeline_second","1.0.0"); (void)connector.connect("pipeline_incompatible","1.0.0");
 ModelPipelineBuilder builder(connector);
 auto pipeline = builder.add_stage("pipeline_first").add_stage("pipeline_second").build("feature_to_scalar");
 assert(pipeline.input_features()==2 && pipeline.output_features()==1 && pipeline.stages.size()==2);
 ModelOrchestrator orchestrator(connector); orchestrator.register_pipeline(pipeline);
 assert(orchestrator.pipelines()==std::vector<std::string>({"feature_to_scalar"}));
 auto output=orchestrator.execute("feature_to_scalar", Tensor({2,2},{0.1F,0.2F,-0.3F,0.7F}));
 assert(output.shape()==std::vector<std::size_t>({2,1}));
 auto desc=orchestrator.describe("feature_to_scalar"); assert(desc.stages[0].model_id=="pipeline_first" && desc.stages[1].model_id=="pipeline_second");
 bool mismatch=false; try { ModelPipelineBuilder b(connector); (void)b.add_stage("pipeline_first").add_stage("pipeline_incompatible").build("bad"); } catch(const std::invalid_argument&) { mismatch=true; } assert(mismatch);
 bool duplicate=false; try { ModelPipelineBuilder b(connector); (void)b.add_stage("pipeline_first").add_stage("pipeline_first"); } catch(const std::invalid_argument&) { duplicate=true; } assert(duplicate);
 bool bad_input=false; try { (void)orchestrator.execute("feature_to_scalar",Tensor({1,3},{1,2,3})); } catch(const std::invalid_argument&) { bad_input=true; } assert(bad_input);
 bool missing=false; try { (void)orchestrator.execute("missing",Tensor({1,2},{1,2})); } catch(const std::out_of_range&) { missing=true; } assert(missing);
 assert(orchestrator.unregister_pipeline("feature_to_scalar")); assert(!orchestrator.unregister_pipeline("feature_to_scalar")); assert(orchestrator.pipelines().empty());
 (void)connector.disconnect("pipeline_first"); (void)connector.disconnect("pipeline_second"); (void)connector.disconnect("pipeline_incompatible");
 std::filesystem::remove_all(root,ec); return 0;
}
