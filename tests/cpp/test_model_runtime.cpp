#include "nexcomp/models/model_runtime.hpp"
#include "nexcomp/models/layers.hpp"

#include <cassert>
#include <filesystem>
#include <stdexcept>

using namespace nexcomp::models;

int main() {
    const auto root=std::filesystem::temp_directory_path()/"nexcomp_model_runtime_test";
    std::error_code ec; std::filesystem::remove_all(root,ec);
    ModelRegistry registry(root);

    MLP mlp(2,5,1,11);
    ModelMetadata mm;
    mm.id="runtime_mlp"; mm.name="Runtime MLP"; mm.task="regression";
    mm.architecture="MLP"; mm.version_major=1; mm.version_minor=0; mm.version_patch=0;
    (void)registry.save_mlp(mm,mlp);

    ModelBuilder builder(2,23);
    builder.add_dense(6,ActivationKind::Tanh).add_dense(3,ActivationKind::None);
    auto sequential=builder.build();
    ModelMetadata sm;
    sm.id="runtime_seq"; sm.name="Runtime Sequential"; sm.task="features";
    sm.architecture="Sequential"; sm.version_major=1; sm.version_minor=0; sm.version_patch=0;
    (void)registry.save_sequential(sm,sequential);

    ModelRuntime runtime(registry);
    runtime.load("runtime_mlp","1.0.0");
    runtime.load("runtime_seq","1.0.0");
    assert(runtime.state("runtime_mlp")==ModelState::Ready);
    assert(runtime.state("runtime_seq")==ModelState::Ready);
    assert(runtime.loaded_models().size()==2);
    const auto descriptor=runtime.describe("runtime_seq");
    assert(descriptor.metadata.task=="features");
    assert(descriptor.input_shape==std::vector<std::size_t>({2}));
    assert(descriptor.output_shape==std::vector<std::size_t>({3}));
    assert(descriptor.state==ModelState::Ready);

    bool not_running=false;
    try { (void)runtime.infer("runtime_mlp",Tensor({1,2},{0.2F,0.4F})); }
    catch(const std::logic_error&) { not_running=true; }
    assert(not_running);

    runtime.start("runtime_mlp");
    runtime.start("runtime_seq");
    assert(runtime.state("runtime_mlp")==ModelState::Running);
    const auto mlp_output=runtime.infer("runtime_mlp",Tensor({2,2},{0.2F,0.4F,-0.1F,0.7F}));
    const auto seq_output=runtime.infer("runtime_seq",Tensor({2,2},{0.2F,0.4F,-0.1F,0.7F}));
    assert(mlp_output.shape()==std::vector<std::size_t>({2,1}));
    assert(seq_output.shape()==std::vector<std::size_t>({2,3}));

    bool bad_shape=false;
    try { (void)runtime.infer("runtime_mlp",Tensor({1,3},{1.0F,2.0F,3.0F})); }
    catch(const std::invalid_argument&) { bad_shape=true; }
    assert(bad_shape);
    assert(runtime.state("runtime_mlp")==ModelState::Running);

    runtime.stop("runtime_mlp");
    assert(runtime.state("runtime_mlp")==ModelState::Stopped);
    bool stopped_rejected=false;
    try { (void)runtime.infer("runtime_mlp",Tensor({1,2},{0.1F,0.2F})); }
    catch(const std::logic_error&) { stopped_rejected=true; }
    assert(stopped_rejected);

    runtime.start("runtime_mlp");
    assert(runtime.state("runtime_mlp")==ModelState::Running);
    assert(runtime.unload("runtime_mlp"));
    assert(!runtime.unload("runtime_mlp"));
    assert(runtime.loaded_models().size()==1);
    runtime.stop("runtime_seq");
    assert(runtime.state("runtime_seq")==ModelState::Stopped);
    assert(runtime.unload("runtime_seq"));
    assert(runtime.loaded_models().empty());

    bool missing=false;
    try { (void)runtime.state("missing"); }
    catch(const std::out_of_range&) { missing=true; }
    assert(missing);

    std::filesystem::remove_all(root,ec);
    return 0;
}
