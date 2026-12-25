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

    // Stable fused cross-entropy and its logits gradient.
    Variable extreme_logits(Tensor({2, 3}, {10000.0F, 9999.0F, 9998.0F, -10000.0F, -9998.0F, -9999.0F}), true);
    Variable class_ids(Tensor({2, 1}, {0.0F, 1.0F}));
    auto classification_loss = cross_entropy_loss(extreme_logits, class_ids);
    assert(std::isfinite(classification_loss.data()[0]));
    classification_loss.backward();
    for (float value : extreme_logits.grad().values()) assert(std::isfinite(value));

    Variable balanced_logits(Tensor({1, 2}, {0.0F, 0.0F}), true);
    Variable first_class(Tensor({1, 1}, {0.0F}));
    auto balanced_loss = cross_entropy_loss(balanced_logits, first_class);
    assert(std::abs(balanced_loss.data()[0] - 0.69314718F) < 1.0e-5F);
    balanced_loss.backward();
    assert(std::abs(balanced_logits.grad().at(0, 0) + 0.5F) < 1.0e-5F);
    assert(std::abs(balanced_logits.grad().at(0, 1) - 0.5F) < 1.0e-5F);

    // Deterministic split: every sample appears in exactly one partition.
    std::vector<float> split_x, split_y;
    for (int i = 0; i < 100; ++i) { split_x.push_back(static_cast<float>(i)); split_y.push_back(static_cast<float>(i % 3)); }
    Dataset split_source(Tensor({100, 1}, std::move(split_x)), Tensor({100, 1}, std::move(split_y)));
    const auto partition = split_dataset(split_source, 0.7F, 0.15F, 0.15F, 77);
    assert(partition.train.size() == 70 && partition.validation.size() == 15 && partition.test.size() == 15);
    std::vector<int> seen(100, 0);
    const auto mark = [&](const Dataset& part) { for (float value : part.inputs().values()) ++seen[static_cast<std::size_t>(value)]; };
    mark(partition.train); mark(partition.validation); mark(partition.test);
    for (int count : seen) assert(count == 1);
    const auto partition_again = split_dataset(split_source, 0.7F, 0.15F, 0.15F, 77);
    for (std::size_t i = 0; i < partition.train.size(); ++i) assert(partition.train.inputs()[i] == partition_again.train.inputs()[i]);

    // Train a three-class classifier on separable synthetic clusters.
    std::vector<float> class_x, class_y;
    for (int i = 0; i < 180; ++i) {
        const int category = i % 3;
        const float offset = static_cast<float>((i / 3) % 20) * 0.015F;
        if (category == 0) { class_x.push_back(-1.0F + offset); class_x.push_back(-0.8F - offset); }
        else if (category == 1) { class_x.push_back(1.0F - offset); class_x.push_back(-0.8F + offset); }
        else { class_x.push_back(offset); class_x.push_back(1.0F - offset); }
        class_y.push_back(static_cast<float>(category));
    }
    Dataset all_classes(Tensor({180, 2}, std::move(class_x)), Tensor({180, 1}, std::move(class_y)));
    const auto class_split = split_dataset(all_classes, 0.7F, 0.15F, 0.15F, 2026);
    MLP classifier(2, 16, 3, 42);
    TrainingOptions classification_options;
    classification_options.epochs = 180; classification_options.batch_size = 16;
    classification_options.learning_rate = 0.02F; classification_options.optimizer = OptimizerKind::Adam;
    classification_options.seed = 19; classification_options.early_stopping_patience = 20;
    classification_options.min_delta = 1.0e-4F;
    const auto classification_result = trainer.fit_classifier(classifier, class_split.train, class_split.validation, classification_options);
    assert(classification_result.epochs_trained > 0 && classification_result.epochs_trained <= classification_options.epochs);
    assert(classification_result.validation_losses.size() == classification_result.epochs_trained);
    assert(classification_result.validation_accuracies.size() == classification_result.epochs_trained);
    assert(trainer.accuracy(classifier, class_split.test) > 0.90F);
    assert(std::isfinite(trainer.evaluate_classification_loss(classifier, class_split.test)));

    // Builder creates arbitrary-depth dense networks and Trainer accepts the common interface.
    ModelBuilder builder(2, 314);
    builder.add_dense(12, ActivationKind::ReLU)
           .add_dense(8, ActivationKind::Tanh)
           .add_dense(3, ActivationKind::None);
    auto sequential = builder.build();
    assert(sequential.layer_count() == 3);
    assert(sequential.input_features() == 2);
    assert(sequential.output_features() == 3);
    assert(sequential.parameters().size() == 6);
    Variable sample_batch(Tensor({2, 2}, {0.1F, 0.2F, -0.3F, 0.4F}));
    const auto sample_output = sequential.forward(sample_batch);
    assert(sample_output.data().shape() == std::vector<std::size_t>({2, 3}));

    ModelBuilder sequential_classifier_builder(2, 42);
    sequential_classifier_builder.add_dense(16, ActivationKind::ReLU)
                                 .add_dense(3, ActivationKind::None);
    auto sequential_classifier = sequential_classifier_builder.build();
    const auto sequential_result = trainer.fit_classifier(
        sequential_classifier, class_split.train, class_split.validation, classification_options);
    assert(sequential_result.epochs_trained > 0);
    assert(trainer.accuracy(sequential_classifier, class_split.test) > 0.90F);

    bool empty_architecture_rejected = false;
    try { (void)ModelBuilder(2).build(); }
    catch (const std::invalid_argument&) { empty_architecture_rejected = true; }
    assert(empty_architecture_rejected);

    bool zero_layer_rejected = false;
    try { ModelBuilder invalid_builder(2); invalid_builder.add_dense(0); }
    catch (const std::invalid_argument&) { zero_layer_rejected = true; }
    assert(zero_layer_rejected);

    // Differentiable activation gradients.
    Variable activation_input(Tensor({1, 3}, {-1.0F, 0.0F, 1.0F}), true);
    auto activation_output = tanh(sigmoid(activation_input));
    activation_output.backward(Tensor({1, 3}, {1.0F, 1.0F, 1.0F}));
    for (float gradient : activation_input.grad().values()) assert(std::isfinite(gradient));

    bool bad_label = false;
    try { Variable invalid_labels(Tensor({1, 1}, {3.5F})); Variable one_logit(Tensor({1, 3}, {1.0F, 2.0F, 3.0F}), true); (void)cross_entropy_loss(one_logit, invalid_labels); }
    catch (const std::invalid_argument&) { bad_label = true; }
    assert(bad_label);
    return 0;
}
