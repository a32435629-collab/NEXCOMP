#pragma once

#include "nexcomp/models/model_registry.hpp"
#include "nexcomp/models/training.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace nexcomp::models {

struct ModelCreationRequest {
    ModelMetadata metadata;
    // "auto", "MLP", or "Sequential". Auto currently selects MLP.
    std::string architecture{"auto"};
    std::size_t hidden_features{0}; // zero selects max(8, input_features * 2)
    float validation_fraction{0.2F};
    float test_fraction{0.2F};
    float minimum_accuracy{0.75F}; // classification quality gate
    float maximum_test_loss{0.05F}; // regression validation-loss gate (legacy field name)
    TrainingOptions training;
};

struct ModelCreationReport {
    bool published{false};
    std::string rejection_reason;
    float validation_loss{0.0F};
    float validation_accuracy{0.0F};
    float test_loss{0.0F};
    float test_accuracy{0.0F};
    std::filesystem::path artifact_directory;
    TrainingResult training;
    std::unique_ptr<TrainableModel> model;
};

// Creates and trains a native model from caller-supplied data. It never
// downloads data or executes generated/downloaded code.
class AutonomousModelCreator {
public:
    explicit AutonomousModelCreator(const ModelRegistry& registry) noexcept;
    [[nodiscard]] ModelCreationReport create(const ModelCreationRequest& request,
                                             const Dataset& dataset) const;
private:
    const ModelRegistry& registry_;
};

} // namespace nexcomp::models
