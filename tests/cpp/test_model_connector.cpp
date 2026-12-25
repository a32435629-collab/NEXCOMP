#include "nexcomp/models/model_connector.hpp"
#include "nexcomp/models/layers.hpp"

#include <cassert>
#include <filesystem>
#include <stdexcept>

using namespace nexcomp::models;

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_model_connector_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);

    ModelRegistry registry(root);
    MLP mlp(2, 4, 1, 31);
    ModelMetadata metadata;
    metadata.id = "connector_mlp";
    metadata.name = "Connector MLP";
    metadata.task = "regression";
    metadata.architecture = "MLP";
    metadata.version_major = 1;
    metadata.version_minor = 2;
    metadata.version_patch = 0;
    (void)registry.save_mlp(metadata, mlp);

    ModelBuilder builder(2, 17);
    builder.add_dense(5, ActivationKind::Tanh).add_dense(2, ActivationKind::None);
    auto sequential = builder.build();
    ModelMetadata sequential_metadata;
    sequential_metadata.id = "connector_seq";
    sequential_metadata.name = "Connector Sequential";
    sequential_metadata.task = "embedding";
    sequential_metadata.architecture = "Sequential";
    sequential_metadata.version_major = 2;
    sequential_metadata.version_minor = 0;
    sequential_metadata.version_patch = 1;
    (void)registry.save_sequential(sequential_metadata, sequential);

    ModelConnector connector(registry);
    const auto mlp_info = connector.connect("connector_mlp", "1.2.0");
    const auto seq_info = connector.connect("connector_seq", "2.0.1");
    assert(mlp_info.version == "1.2.0");
    assert(mlp_info.runtime.state == ModelState::Running);
    assert(seq_info.runtime.output_shape == std::vector<std::size_t>({2}));
    assert(connector.connections() == std::vector<std::string>({"connector_mlp", "connector_seq"}));

    const auto output = connector.invoke(
        "connector_mlp", Tensor({2, 2}, {0.1F, 0.2F, -0.3F, 0.7F}));
    assert(output.shape() == std::vector<std::size_t>({2, 1}));
    const auto seq_output = connector.invoke(
        "connector_seq", Tensor({1, 2}, {0.4F, -0.2F}));
    assert(seq_output.shape() == std::vector<std::size_t>({1, 2}));

    const auto described = connector.describe("connector_mlp");
    assert(described.model_id == "connector_mlp");
    assert(described.version == "1.2.0");
    assert(described.runtime.state == ModelState::Running);

    bool duplicate_rejected = false;
    try { (void)connector.connect("connector_mlp", "1.2.0"); }
    catch (const std::logic_error&) { duplicate_rejected = true; }
    assert(duplicate_rejected);

    bool missing_rejected = false;
    try { (void)connector.invoke("missing", Tensor({1, 2}, {0.0F, 0.0F})); }
    catch (const std::out_of_range&) { missing_rejected = true; }
    assert(missing_rejected);

    assert(connector.disconnect("connector_mlp"));
    assert(!connector.disconnect("connector_mlp"));
    assert(connector.connections() == std::vector<std::string>({"connector_seq"}));
    assert(connector.disconnect("connector_seq"));
    assert(connector.connections().empty());

    std::filesystem::remove_all(root, ec);
    return 0;
}
