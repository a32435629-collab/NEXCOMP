#pragma once

#include "nexcomp/models/layers.hpp"
#include "nexcomp/models/model.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nexcomp::models {

struct RegisteredMLP {
    ModelMetadata metadata;
    std::unique_ptr<MLP> model;
    std::filesystem::path artifact_directory;
};

// Immutable, versioned storage for native MLP models.
// Each version is stored under root/<model-id>/<major.minor.patch>/.
class ModelRegistry {
public:
    explicit ModelRegistry(std::filesystem::path root);

    [[nodiscard]] std::filesystem::path save_mlp(
        const ModelMetadata& metadata, const MLP& model) const;

    [[nodiscard]] RegisteredMLP load_mlp(
        const std::string& model_id, const std::string& version) const;

    [[nodiscard]] std::vector<std::string> versions(
        const std::string& model_id) const;

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return root_; }

private:
    std::filesystem::path root_;
};

} // namespace nexcomp::models
