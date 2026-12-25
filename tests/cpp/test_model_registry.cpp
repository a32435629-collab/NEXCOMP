#include "nexcomp/models/model_registry.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <string>

using namespace nexcomp::models;

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_model_registry_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);

    ModelRegistry registry(root);
    MLP original(2, 5, 1, 42);
    const auto parameters = original.parameters();
    for (std::size_t p = 0; p < parameters.size(); ++p) {
        Tensor values = parameters[p]->data();
        for (std::size_t i = 0; i < values.size(); ++i)
            values[i] = static_cast<float>(p * 10 + i) * 0.025F;
        parameters[p]->set_data(std::move(values));
    }

    ModelMetadata metadata;
    metadata.id = "regression_demo";
    metadata.name = "Regression Demo";
    metadata.task = "regression";
    metadata.architecture = "MLP";
    metadata.version_major = 1;
    metadata.version_minor = 2;
    metadata.version_patch = 0;

    const auto saved = registry.save_mlp(metadata, original);
    assert(std::filesystem::exists(saved / "model.nxm"));
    assert(std::filesystem::exists(saved / "model.nxcfg"));
    assert(std::filesystem::exists(saved / "model.nxw"));

    auto loaded = registry.load_mlp("regression_demo", "1.2.0");
    assert(loaded.metadata.name == metadata.name);
    assert(loaded.metadata.task == metadata.task);
    assert(loaded.model->input_features() == 2);
    assert(loaded.model->hidden_features() == 5);
    assert(loaded.model->output_features() == 1);

    const auto restored = loaded.model->parameters();
    for (std::size_t p = 0; p < parameters.size(); ++p) {
        assert(restored[p]->data().shape() == parameters[p]->data().shape());
        for (std::size_t i = 0; i < parameters[p]->data().size(); ++i)
            assert(restored[p]->data()[i] == parameters[p]->data()[i]);
    }

    Variable input(Tensor({2, 2}, {0.2F, 0.4F, -0.1F, 0.7F}));
    const auto expected = original.forward(input).data();
    const auto actual = loaded.model->forward(input).data();
    for (std::size_t i = 0; i < expected.size(); ++i)
        assert(std::abs(expected[i] - actual[i]) < 1.0e-7F);

    const auto versions = registry.versions("regression_demo");
    assert(versions.size() == 1 && versions.front() == "1.2.0");

    bool duplicate_rejected = false;
    try { (void)registry.save_mlp(metadata, original); }
    catch (const std::runtime_error&) { duplicate_rejected = true; }
    assert(duplicate_rejected);

    bool traversal_rejected = false;
    try { (void)registry.load_mlp("../escape", "1.0.0"); }
    catch (const std::invalid_argument&) { traversal_rejected = true; }
    assert(traversal_rejected);

    // Corrupt a payload byte; checksum validation must reject it.
    const auto weights_path = saved / "model.nxw";
    {
        std::fstream file(weights_path, std::ios::binary | std::ios::in | std::ios::out);
        assert(file.good());
        file.seekg(-1, std::ios::end);
        char byte = 0;
        file.read(&byte, 1);
        byte ^= 0x5A;
        file.seekp(-1, std::ios::end);
        file.write(&byte, 1);
    }
    bool corruption_rejected = false;
    try { (void)registry.load_mlp("regression_demo", "1.2.0"); }
    catch (const std::runtime_error&) { corruption_rejected = true; }
    assert(corruption_rejected);

    std::filesystem::remove_all(root, ec);
    return 0;
}
