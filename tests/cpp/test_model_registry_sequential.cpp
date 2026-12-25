#include "nexcomp/models/model_registry.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <stdexcept>

using namespace nexcomp::models;

int main() {
    const auto root=std::filesystem::temp_directory_path()/"nexcomp_registry_sequential_test";
    std::error_code ec; std::filesystem::remove_all(root,ec);
    ModelRegistry registry(root);

    ModelBuilder builder(3,77);
    builder.add_dense(8,ActivationKind::Tanh).add_dense(4,ActivationKind::None);
    auto original=builder.build();
    ModelMetadata metadata;
    metadata.id="language_encoder"; metadata.name="Language Encoder";
    metadata.task="embedding"; metadata.architecture="Sequential";
    metadata.version_major=1; metadata.version_minor=0; metadata.version_patch=0;

    const auto directory=registry.save_sequential(metadata,original);
    assert(std::filesystem::exists(directory/"model.nxm"));
    assert(std::filesystem::exists(directory/"model.nxcfg"));
    assert(std::filesystem::exists(directory/"model.nxw"));

    auto restored=registry.load_sequential("language_encoder","1.0.0");
    assert(restored.metadata.id==metadata.id);
    assert(restored.model->input_features()==3);
    assert(restored.model->output_features()==4);
    assert(restored.model->layer_count()==2);
    assert(restored.model->configuration()[0].units==8);
    assert(restored.model->configuration()[0].activation==ActivationKind::Tanh);
    assert(restored.model->configuration()[1].activation==ActivationKind::None);

    const auto a=original.forward(Variable(Tensor({2,3},{0.1F,0.2F,0.3F,-0.5F,0.7F,0.9F}))).data();
    const auto b=restored.model->forward(Variable(Tensor({2,3},{0.1F,0.2F,0.3F,-0.5F,0.7F,0.9F}))).data();
    assert(a.shape()==b.shape());
    for(std::size_t i=0;i<a.size();++i) assert(std::abs(a[i]-b[i])<1.0e-7F);

    const auto listed=registry.model_ids();
    assert(listed.size()==1 && listed.front()=="language_encoder");
    const auto versions=registry.versions("language_encoder");
    assert(versions.size()==1 && versions.front()=="1.0.0");
    const auto info=registry.read_metadata("language_encoder","1.0.0");
    assert(info.name==metadata.name && info.architecture=="Sequential");

    bool immutable=false;
    try { (void)registry.save_sequential(metadata,original); }
    catch(const std::runtime_error&) { immutable=true; }
    assert(immutable);

    bool traversal=false;
    try { (void)registry.read_metadata("../outside","1.0.0"); }
    catch(const std::invalid_argument&) { traversal=true; }
    assert(traversal);

    std::filesystem::remove_all(root,ec);
    return 0;
}
