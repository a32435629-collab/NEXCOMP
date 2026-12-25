#include "nexcomp/models/dataset.hpp"

#include <algorithm>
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
