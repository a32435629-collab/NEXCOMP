#include "nexcomp/models/dataset.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>

namespace nexcomp::models {

Dataset::Dataset(Tensor inputs, Tensor targets)
    : inputs_(std::move(inputs)), targets_(std::move(targets)) {
    if (inputs_.rank() != 2 || targets_.rank() != 2)
        throw std::invalid_argument("Dataset inputs and targets must be rank-2 tensors");
    if (inputs_.shape()[0] == 0 || inputs_.shape()[1] == 0 || targets_.shape()[1] == 0)
        throw std::invalid_argument("Dataset dimensions must be non-zero");
    if (inputs_.shape()[0] != targets_.shape()[0])
        throw std::invalid_argument("Dataset input and target sample counts differ");
}

Tensor Dataset::select_rows(const Tensor& source, const std::vector<std::size_t>& indices) const {
    if (source.rank() != 2) throw std::invalid_argument("Row selection expects rank-2 tensor");
    Tensor result({indices.size(), source.shape()[1]}, 0.0F);
    for (std::size_t row = 0; row < indices.size(); ++row) {
        if (indices[row] >= source.shape()[0]) throw std::out_of_range("Dataset row index out of range");
        for (std::size_t col = 0; col < source.shape()[1]; ++col)
            result.at(row, col) = source.at(indices[row], col);
    }
    return result;
}

std::pair<Tensor, Tensor> Dataset::batch(const std::vector<std::size_t>& indices) const {
    if (indices.empty()) throw std::invalid_argument("Cannot create an empty batch");
    return {select_rows(inputs_, indices), select_rows(targets_, indices)};
}

DatasetSplit split_dataset(const Dataset& dataset, float train_fraction,
                               float validation_fraction, float test_fraction,
                               std::uint32_t seed) {
    if (!std::isfinite(train_fraction) || !std::isfinite(validation_fraction) ||
        !std::isfinite(test_fraction) || train_fraction <= 0.0F ||
        validation_fraction <= 0.0F || test_fraction <= 0.0F ||
        std::abs((train_fraction + validation_fraction + test_fraction) - 1.0F) > 1.0e-5F)
        throw std::invalid_argument("Dataset split fractions must be non-negative and sum to one");
    const std::size_t count = dataset.size();
    const auto train_count = static_cast<std::size_t>(std::floor(train_fraction * count));
    const auto validation_count = static_cast<std::size_t>(std::floor(validation_fraction * count));
    const std::size_t test_count = count - train_count - validation_count;
    if (train_count == 0 || (validation_fraction > 0.0F && validation_count == 0) ||
        (test_fraction > 0.0F && test_count == 0))
        throw std::invalid_argument("Dataset is too small for the requested split fractions");
    std::vector<std::size_t> indices(count);
    std::iota(indices.begin(), indices.end(), 0);
    std::mt19937 generator(seed);
    std::shuffle(indices.begin(), indices.end(), generator);
    const auto make = [&](std::size_t begin, std::size_t size) {
        std::vector<std::size_t> selected(indices.begin() + static_cast<std::ptrdiff_t>(begin),
            indices.begin() + static_cast<std::ptrdiff_t>(begin + size));
        return Dataset(dataset.select_rows(dataset.inputs(), selected),
                       dataset.select_rows(dataset.targets(), selected));
    };
    return {make(0, train_count), make(train_count, validation_count),
            make(train_count + validation_count, test_count)};
}

DataLoader::DataLoader(const Dataset& dataset, std::size_t batch_size, bool shuffle, std::uint32_t seed)
    : dataset_(dataset), batch_size_(batch_size), shuffle_(shuffle), seed_(seed) {
    if (batch_size == 0) throw std::invalid_argument("Batch size must be positive");
}

std::vector<std::vector<std::size_t>> DataLoader::batches(std::size_t epoch) const {
    std::vector<std::size_t> indices(dataset_.size());
    std::iota(indices.begin(), indices.end(), 0);
    if (shuffle_) {
        std::mt19937 generator(seed_ + static_cast<std::uint32_t>(epoch));
        std::shuffle(indices.begin(), indices.end(), generator);
    }
    std::vector<std::vector<std::size_t>> result;
    for (std::size_t offset = 0; offset < indices.size(); offset += batch_size_) {
        const auto end = std::min(offset + batch_size_, indices.size());
        result.emplace_back(indices.begin() + static_cast<std::ptrdiff_t>(offset),
                            indices.begin() + static_cast<std::ptrdiff_t>(end));
    }
    return result;
}

} // namespace nexcomp::models
