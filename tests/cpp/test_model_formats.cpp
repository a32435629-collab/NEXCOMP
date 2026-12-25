#include "nexcomp/models/model_formats.hpp"
#include "nexcomp/models/layers.hpp"
#include "nexcomp/models/model_registry.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

using namespace nexcomp::models;

int main() {
    const auto root=std::filesystem::temp_directory_path()/"nexcomp_model_formats_test";
    std::error_code ec; std::filesystem::remove_all(root,ec);
    std::filesystem::create_directories(root);

    Dataset original(Tensor({3,2},{1.0F,2.0F,3.0F,4.0F,5.0F,6.0F}),
                     Tensor({3,1},{7.0F,8.0F,9.0F}));
    const auto dataset_path=root/"samples.nxd";
    DatasetFile::save(dataset_path,original);
    const auto restored=DatasetFile::load(dataset_path);
    assert(restored.inputs().shape()==original.inputs().shape());
    assert(restored.targets().shape()==original.targets().shape());
    for(std::size_t i=0;i<original.inputs().size();++i)
        assert(restored.inputs()[i]==original.inputs()[i]);
    for(std::size_t i=0;i<original.targets().size();++i)
        assert(restored.targets()[i]==original.targets()[i]);

    ModelRegistry registry(root/"registry");
    MLP model(2,3,1,7);
    ModelMetadata metadata;
    metadata.id="pack_test"; metadata.name="Pack Test"; metadata.task="regression";
    metadata.architecture="MLP"; metadata.version_major=1;
    metadata.version_minor=0; metadata.version_patch=0;
    const auto model_dir=registry.save_mlp(metadata,model);
    const auto package=root/"model.nxpack";
    ModelPackage::pack_directory(model_dir,package);
    const auto extracted=root/"extracted";
    ModelPackage::unpack(package,extracted);
    ModelRegistry extracted_registry(root/"extracted_registry");
    // Copying the extracted version directory into a registry root preserves its
    // original semantic-version layout and lets the regular registry validate it.
    std::filesystem::create_directories(root/"extracted_registry"/"pack_test");
    std::filesystem::copy(extracted,root/"extracted_registry"/"pack_test"/"1.0.0",
                          std::filesystem::copy_options::recursive);
    const auto loaded=extracted_registry.load_mlp("pack_test","1.0.0");
    assert(loaded.metadata.name=="Pack Test");

    bool existing_rejected=false;
    try { (void)ModelPackage::unpack(package,extracted); }
    catch(const std::invalid_argument&) { existing_rejected=true; }
    assert(existing_rejected);

    const auto corrupt=root/"corrupt.nxd";
    std::filesystem::copy_file(dataset_path,corrupt);
    {
        std::fstream file(corrupt,std::ios::binary|std::ios::in|std::ios::out);
        file.seekp(-1,std::ios::end); char byte{}; file.read(&byte,1);
        file.seekp(-1,std::ios::end); byte^=0x55; file.write(&byte,1);
    }
    bool checksum_rejected=false;
    try { (void)DatasetFile::load(corrupt); }
    catch(const std::runtime_error&) { checksum_rejected=true; }
    assert(checksum_rejected);

    std::filesystem::remove_all(root,ec);
    return 0;
}
