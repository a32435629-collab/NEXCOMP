#include "nexcomp/models/text_dataset_builder.hpp"

#include <cassert>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nexcomp::models;

int main() {
    TextDatasetBuilder builder;
    std::vector<LabeledTextSample> samples{
        {"C++ uses deterministic static typing.", "types", "https://docs.example/cpp", 0.95F},
        {"Rust uses deterministic static typing.", "types", "https://docs.example/rust", 0.93F},
        {"Java has a managed runtime environment.", "runtime", "https://docs.example/java", 0.96F},
        {"The runtime manages application execution.", "runtime", "https://docs.example/runtime", 0.91F},
        {"Compiler checks declared types.", "types", "https://docs.example/compiler", 0.90F},
        {"A virtual machine executes bytecode.", "runtime", "https://docs.example/vm", 0.92F},
        {"C++ uses deterministic static typing!!!", "types", "https://duplicate.example", 0.95F},
        {"Unverified sample must be skipped.", "types", "https://weak.example", 0.2F},
        {"Missing source is rejected.", "runtime", "", 1.0F}
    };

    TextDatasetOptions options;
    options.feature_dimensions = 64;
    options.minimum_samples_per_class = 2;
    const auto report = builder.build(samples, options);
    assert(report.dataset.has_value());
    assert(report.input_samples == samples.size());
    assert(report.accepted_samples == 6);
    assert(report.duplicate_samples == 1);
    assert(report.rejected_samples == 2);
    assert(report.class_count == 2);
    assert(report.dataset->size() == 6);
    assert(report.dataset->input_features() == 64);
    assert(report.dataset->target_features() == 1);
    assert(report.class_labels[0] == "runtime");
    assert(report.class_labels[1] == "types");
    for (const float target : report.dataset->targets().values())
        assert(target == 0.0F || target == 1.0F);
    for (std::size_t row = 0; row < report.dataset->size(); ++row) {
        double norm = 0.0;
        for (std::size_t col = 0; col < report.dataset->input_features(); ++col) {
            const auto value = report.dataset->inputs().at(row, col);
            assert(std::isfinite(value));
            norm += static_cast<double>(value) * value;
        }
        assert(std::abs(norm - 1.0) < 1.0e-4);
    }

    auto insufficient = samples;
    insufficient.resize(3);
    const auto rejected = builder.build(insufficient, options);
    assert(!rejected.dataset.has_value());
    assert(rejected.class_count < 2 || rejected.accepted_samples < 5);

    bool invalid_options = false;
    try {
        options.feature_dimensions = 0;
        (void)builder.build(samples, options);
    } catch (const std::invalid_argument&) {
        invalid_options = true;
    }
    assert(invalid_options);
    return 0;
}
