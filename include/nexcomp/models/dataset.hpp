#pragma once

#include "nexcomp/models/tensor.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace nexcomp::models {

class Dataset {
public:
    Dataset(Tensor inputs, Tensor targets);
    [[nodiscard]] std::size_t size() const noexcept { return inputs_.shape()[0]; }
    [[nodiscard]] std::size_t input_features() const noexcept { return inputs_.shape()[1]; }
    [[nodiscard]] std::size_t target_features() const noexcept { return targets_.shape()[1]; }
    [[nodiscard]] const Tensor& inputs() const noexcept { return inputs_; }
    [[nodiscard]] const Tensor& targets() const noexcept { return targets_; }
    [[nodiscard]] Tensor select_rows(const Tensor& source, const std::vector<std::size_t>& indices) const;
    [[nodiscard]] std::pair<Tensor, Tensor> batch(const std::vector<std::size_t>& indices) const;
private:
    Tensor inputs_;
    Tensor targets_;
};

struct DatasetSplit {
    Dataset train;
    Dataset validation;
    Dataset test;
};

[[nodiscard]] DatasetSplit split_dataset(const Dataset& dataset, float train_fraction,
                                         float validation_fraction, float test_fraction,
                                         std::uint32_t seed = 1);

class DataLoader {
public:
    DataLoader(const Dataset& dataset, std::size_t batch_size, bool shuffle = true,
               std::uint32_t seed = 1);
    [[nodiscard]] std::vector<std::vector<std::size_t>> batches(std::size_t epoch = 0) const;
private:
    const Dataset& dataset_;
    std::size_t batch_size_;
    bool shuffle_;
    std::uint32_t seed_;
};

} // namespace nexcomp::models
