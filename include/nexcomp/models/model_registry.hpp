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

struct RegisteredSequential {
    ModelMetadata metadata;
    std::unique_ptr<SequentialModel> model;
    std::filesystem::path artifact_directory;
};

// Immutable, versioned storage for native trainable models.
class ModelRegistry {
public:
    explicit ModelRegistry(std::filesystem::path root);

    [[nodiscard]] std::filesystem::path save_mlp(
        const ModelMetadata& metadata, const MLP& model) const;
    [[nodiscard]] RegisteredMLP load_mlp(
        const std::string& model_id, const std::string& version) const;

    [[nodiscard]] std::filesystem::path save_sequential(
        const ModelMetadata& metadata, const SequentialModel& model) const;
    [[nodiscard]] RegisteredSequential load_sequential(
        const std::string& model_id, const std::string& version) const;

    [[nodiscard]] ModelMetadata read_metadata(
        const std::string& model_id, const std::string& version) const;
    [[nodiscard]] std::vector<std::string> model_ids() const;
    [[nodiscard]] std::vector<std::string> versions(
        const std::string& model_id) const;

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return root_; }

private:
    std::filesystem::path root_;
};

} // namespace nexcomp::models
