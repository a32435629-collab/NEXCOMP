#include "nexcomp/models/model_creation.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <vector>

using namespace nexcomp::models;

int main() {
    const auto root = std::filesystem::temp_directory_path() / "nexcomp_autonomous_creation_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    ModelRegistry registry(root);
    AutonomousModelCreator creator(registry);

    // Two linearly separable classes. Labels are integer class IDs, not one-hot vectors.
    std::vector<float> x, y;
    for (int i = 0; i < 100; ++i) {
        const float value = -1.0F + 2.0F * static_cast<float>(i) / 99.0F;
        x.push_back(value);
        x.push_back(value * 0.25F);
        y.push_back(value >= 0.0F ? 1.0F : 0.0F);
    }
    Dataset classification(Tensor({100, 2}, std::move(x)), Tensor({100, 1}, std::move(y)));

    ModelCreationRequest request;
    request.metadata.id = "auto_sign_classifier";
    request.metadata.name = "Automatic Sign Classifier";
    request.metadata.task = "binary-classification";
    request.metadata.version_major = 1;
    request.metadata.version_minor = 0;
    request.metadata.version_patch = 0;
    request.architecture = "Sequential";
    request.hidden_features = 8;
    request.minimum_accuracy = 0.90F;
    request.training.epochs = 180;
    request.training.batch_size = 16;
    request.training.learning_rate = 0.01F;
    request.training.early_stopping_patience = 20;
    request.training.seed = 23;

    auto created = creator.create(request, classification);
    assert(created.published);
    assert(created.rejection_reason.empty());
    assert(created.model != nullptr);
    assert(created.test_accuracy >= request.minimum_accuracy);
    assert(std::filesystem::exists(created.artifact_directory / "model.nxm"));
    assert(registry.versions("auto_sign_classifier").size() == 1);
    auto restored = registry.load_sequential("auto_sign_classifier", "1.0.0");
    assert(restored.model->input_features() == 2);
    assert(restored.model->output_features() == 2);

    // A deliberately impossible regression quality target must reject publication.
    std::vector<float> rx, ry;
    for (int i = 0; i < 40; ++i) {
        const float value = static_cast<float>(i) / 10.0F;
        rx.push_back(value);
        ry.push_back(3.0F * value + 2.0F);
    }
    Dataset regression(Tensor({40, 1}, std::move(rx)), Tensor({40, 1}, std::move(ry)));
    ModelCreationRequest reject;
    reject.metadata.id = "rejected_regressor";
    reject.metadata.name = "Rejected Regressor";
    reject.metadata.task = "regression";
    reject.metadata.version_major = 1;
    reject.metadata.version_minor = 0;
    reject.metadata.version_patch = 0;
    reject.architecture = "MLP";
    reject.maximum_test_loss = 0.0F;
    reject.training.epochs = 2;
    reject.training.batch_size = 8;
    auto rejected = creator.create(reject, regression);
    assert(!rejected.published);
    assert(!rejected.rejection_reason.empty());
    assert(registry.versions("rejected_regressor").empty());

    bool invalid_threshold_rejected = false;
    try {
        reject.minimum_accuracy = 1.5F;
        (void)creator.create(reject, regression);
    } catch (const std::invalid_argument&) {
        invalid_threshold_rejected = true;
    }
    assert(invalid_threshold_rejected);

    std::filesystem::remove_all(root, ec);
    return 0;
}
