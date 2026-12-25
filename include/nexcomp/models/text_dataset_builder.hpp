#pragma once

#include "nexcomp/models/dataset.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace nexcomp::models {

struct LabeledTextSample {
    std::string text;
    std::string label;
    std::string source;
    float confidence{1.0F};
};

struct TextDatasetOptions {
    std::size_t feature_dimensions{256};
    std::size_t maximum_samples{100000};
    std::size_t minimum_samples_per_class{2};
    float minimum_confidence{0.70F};
};

struct TextDatasetReport {
    std::optional<Dataset> dataset;
    std::vector<std::string> class_labels;
    std::size_t input_samples{};
    std::size_t accepted_samples{};
    std::size_t rejected_samples{};
    std::size_t duplicate_samples{};
    std::size_t class_count{};
    std::size_t feature_dimensions{};
    std::vector<std::string> diagnostics;
};

// Converts explicitly labeled, provenance-backed text into deterministic
// hashed bag-of-words features. It never invents or infers target labels.
class TextDatasetBuilder {
public:
    [[nodiscard]] TextDatasetReport build(
        const std::vector<LabeledTextSample>& samples,
        const TextDatasetOptions& options = {}) const;
};

} // namespace nexcomp::models
