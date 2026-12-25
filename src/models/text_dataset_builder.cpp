#include "nexcomp/models/text_dataset_builder.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace nexcomp::models {
namespace {

std::string normalize_text(const std::string& text) {
    std::string result;
    bool pending_space = false;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c >= 0x80) {
            if (pending_space && !result.empty()) result.push_back(' ');
            result.push_back(static_cast<char>(std::tolower(c)));
            pending_space = false;
        } else {
            pending_space = true;
        }
    }
    return result;
}

std::vector<std::string> tokenize(const std::string& normalized) {
    std::vector<std::string> tokens;
    std::size_t begin = 0;
    while (begin < normalized.size()) {
        const auto end = normalized.find(' ', begin);
        const auto count = (end == std::string::npos ? normalized.size() : end) - begin;
        if (count != 0) tokens.emplace_back(normalized.substr(begin, count));
        if (end == std::string::npos) break;
        begin = end + 1;
    }
    return tokens;
}

std::uint64_t stable_hash(const std::string& value) noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : value) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

} // namespace

TextDatasetReport TextDatasetBuilder::build(
    const std::vector<LabeledTextSample>& samples, const TextDatasetOptions& options) const {
    if (options.feature_dimensions == 0 || options.maximum_samples == 0 ||
        options.minimum_samples_per_class == 0 ||
        !std::isfinite(options.minimum_confidence) ||
        options.minimum_confidence < 0.0F || options.minimum_confidence > 1.0F)
        throw std::invalid_argument("Invalid text dataset builder options");

    TextDatasetReport report;
    report.input_samples = samples.size();
    report.feature_dimensions = options.feature_dimensions;

    struct Accepted {
        std::string normalized;
        std::string label;
    };
    std::vector<Accepted> accepted;
    std::set<std::pair<std::string, std::string>> seen;
    std::map<std::string, std::size_t> class_counts;

    for (const auto& sample : samples) {
        if (sample.text.empty() || sample.label.empty() || sample.source.empty() ||
            !std::isfinite(sample.confidence) || sample.confidence < options.minimum_confidence ||
            sample.confidence > 1.0F) {
            ++report.rejected_samples;
            continue;
        }
        auto normalized = normalize_text(sample.text);
        if (normalized.empty()) {
            ++report.rejected_samples;
            continue;
        }
        if (!seen.emplace(normalized, sample.label).second) {
            ++report.duplicate_samples;
            continue;
        }
        if (accepted.size() >= options.maximum_samples) {
            ++report.rejected_samples;
            continue;
        }
        accepted.push_back({std::move(normalized), sample.label});
        ++class_counts[sample.label];
    }

    for (const auto& [label, count] : class_counts) {
        if (count >= options.minimum_samples_per_class)
            report.class_labels.push_back(label);
    }
    std::unordered_map<std::string, std::size_t> class_index;
    for (std::size_t i = 0; i < report.class_labels.size(); ++i)
        class_index.emplace(report.class_labels[i], i);

    std::vector<float> input_values;
    std::vector<float> target_values;
    for (const auto& sample : accepted) {
        const auto label = class_index.find(sample.label);
        if (label == class_index.end()) {
            ++report.rejected_samples;
            continue;
        }
        std::vector<float> features(options.feature_dimensions, 0.0F);
        const auto tokens = tokenize(sample.normalized);
        for (const auto& token : tokens) {
            const auto bucket = static_cast<std::size_t>(stable_hash(token) % options.feature_dimensions);
            features[bucket] += 1.0F;
        }
        for (std::size_t i = 1; i < tokens.size(); ++i) {
            const auto bigram = tokens[i - 1] + "\x1f" + tokens[i];
            const auto bucket = static_cast<std::size_t>(stable_hash(bigram) % options.feature_dimensions);
            features[bucket] += 1.0F;
        }
        double squared_norm = 0.0;
        for (const float value : features) squared_norm += static_cast<double>(value) * value;
        if (squared_norm > 0.0) {
            const float norm = static_cast<float>(std::sqrt(squared_norm));
            for (float& value : features) value /= norm;
        }
        input_values.insert(input_values.end(), features.begin(), features.end());
        target_values.push_back(static_cast<float>(label->second));
    }

    report.accepted_samples = target_values.size();
    report.class_count = report.class_labels.size();
    if (report.class_count < 2) {
        report.diagnostics.push_back("At least two explicitly labeled classes with enough samples are required.");
        return report;
    }
    if (report.accepted_samples < 5) {
        report.diagnostics.push_back("At least five eligible samples are required to train and evaluate a model.");
        return report;
    }

    report.dataset.emplace(
        Tensor({report.accepted_samples, options.feature_dimensions}, std::move(input_values)),
        Tensor({report.accepted_samples, 1}, std::move(target_values)));
    report.diagnostics.push_back("Labels were supplied by the caller; no labels were inferred from text.");
    return report;
}

} // namespace nexcomp::models
