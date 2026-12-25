#pragma once

#include "nexcomp/models/dataset.hpp"

#include <filesystem>

namespace nexcomp::models {

// Versioned, checksummed binary persistence for training datasets.
class DatasetFile {
public:
    static void save(const std::filesystem::path& path, const Dataset& dataset);
    [[nodiscard]] static Dataset load(const std::filesystem::path& path);
};

// A deliberately small, non-executable package format for native registry models.
// Only the three known registry artifacts are accepted; paths are never stored.
class ModelPackage {
public:
    static void pack_directory(const std::filesystem::path& model_directory,
                               const std::filesystem::path& package_path);
    [[nodiscard]] static std::filesystem::path unpack(
        const std::filesystem::path& package_path,
        const std::filesystem::path& destination_directory);
};

} // namespace nexcomp::models
