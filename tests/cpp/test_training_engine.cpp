#include "nexcomp/models/training.hpp"

#include <cassert>
#include <cmath>
#include <stdexcept>
#include <vector>

using namespace nexcomp::models;

int main() {
    // Softmax is numerically stable and normalizes each row independently.
    Variable logits(Tensor({2, 3}, {1000.0F, 1001.0F, 999.0F, -2.0F, 0.0F, 2.0F}), true);
    auto probabilities = softmax(logits);
    for (std::size_t row = 0; row < 2; ++row) {
        float sum = 0.0F;
        for (std::size_t col = 0; col < 3; ++col) {
            const float value = probabilities.data().at(row, col);
            assert(std::isfinite(value));
            assert(value >= 0.0F && value <= 1.0F);
            sum += value;
        }
        assert(std::abs(sum - 1.0F) < 1.0e-5F);
    }
    probabilities.backward(Tensor({2, 3}, {1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}));
    for (std::size_t row = 0; row < 2; ++row) {
        float gradient_sum = 0.0F;
        for (std::size_t col = 0; col < 3; ++col)
            gradient_sum += logits.grad().at(row, col);
        assert(std::abs(gradient_sum) < 1.0e-5F);
    }

    // Build a deterministic regression dataset: y = 2*x + 1.
    std::vector<float> input_values;
    std::vector<float> target_values;
    for (int i = 0; i <  40; ++i) {
        const float x = -1.0F + 2.0F * static_cast<float>(i) / 39.0F;
        input_values.push_back(x);
        target_values.push_back(2.0F * x + 1.0F);
    }
    Dataset dataset(Tensor({40, 1}, std::move(input_values)),
                    Tensor({40, 1}, std::move(target_values)));

    DataLoader loader(dataset, 7, false);
    const auto batches = loader.batches();
    assert(batches.size() == 6);
    assert(batches.back().size() == 5);

    MLP model(1, 12, 1, 17);
    Trainer trainer;
    const float before = trainer.evaluate(model, dataset);
    TrainingOptions options;
    options.epochs = 700;
    options.batch_size = 8;
    options.learning_rate = 0.015F;
    options.optimizer = OptimizerKind::Adam;
    options.shuffle = true;
    options.seed = 123;
    const auto result = trainer.fit(model, dataset, options);
    const float after = trainer.evaluate(model, dataset);
    assert(result.epoch_losses.size() == options.epochs);
    assert(result.final_loss() < result.initial_loss());
    assert(after < before * 0.05F);

    // Model rejects incompatible feature dimensions.
    bool shape_error = false;
    try {
        Dataset wrong(Tensor({2, 2}, {1, 2, 3, 4}), Tensor({2, 1}, {1, 2}));
        (void)trainer.evaluate(model, wrong);
    } catch (const std::invalid_argument&) { shape_error = true; }
    assert(shape_error);

    return 0;
}
