#include "nexcomp/models/model_runtime.hpp"

#include "nexcomp/models/layers.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace nexcomp::models {
namespace {

class NativeRuntimeModel final : public IModel {
public:
    NativeRuntimeModel(ModelMetadata metadata, std::unique_ptr<TrainableModel> model)
        : metadata_(std::move(metadata)), model_(std::move(model)),
          input_shape_{model_ ? model_->input_features() : 0},
          output_shape_{model_ ? model_->output_features() : 0} {
        if (!model_) throw std::invalid_argument("Runtime cannot own a null native model");
    }

    [[nodiscard]] const ModelMetadata& metadata() const noexcept override { return metadata_; }
    [[nodiscard]] const std::vector<std::size_t>& input_shape() const noexcept override { return input_shape_; }
    [[nodiscard]] const std::vector<std::size_t>& output_shape() const noexcept override { return output_shape_; }
    [[nodiscard]] ModelState state() const noexcept override { return state_; }

    void load() override {
        if (state_ == ModelState::Failed)
            throw std::logic_error("Failed model cannot be loaded again");
        if (state_ == ModelState::Running)
            throw std::logic_error("Running model must be stopped before loading");
        state_ = ModelState::Ready;
    }

    void start_execution() {
        if (state_ != ModelState::Ready)
            throw std::logic_error("Only a Ready model can be started");
        state_ = ModelState::Running;
    }

    void stop() noexcept override {
        if (state_ != ModelState::Failed) state_ = ModelState::Stopped;
    }

    [[nodiscard]] Tensor infer(const Tensor& input) override {
        if (state_ != ModelState::Running)
            throw std::logic_error("Model must be Running before inference");
        if (input.rank() != 2 || input.shape()[1] != input_shape_.front())
            throw std::invalid_argument("Runtime input must have shape [batch, input_features]");
        try {
            return model_->forward(Variable(input)).data();
        } catch (...) {
            state_ = ModelState::Failed;
            throw;
        }
    }

private:
    ModelMetadata metadata_;
    std::unique_ptr<TrainableModel> model_;
    std::vector<std::size_t> input_shape_;
    std::vector<std::size_t> output_shape_;
    ModelState state_{ModelState::Created};
};

} // namespace

ModelRuntime::ModelRuntime(const ModelRegistry& registry) noexcept : registry_(registry) {}

void ModelRuntime::load(const std::string& model_id, const std::string& version) {
    std::lock_guard lock(mutex_);
    if (models_.contains(model_id))
        throw std::logic_error("Model is already loaded: " + model_id);

    const auto metadata = registry_.read_metadata(model_id, version);
    std::unique_ptr<IModel> instance;
    if (metadata.architecture == "MLP") {
        auto registered = registry_.load_mlp(model_id, version);
        instance = std::make_unique<NativeRuntimeModel>(
            std::move(registered.metadata), std::move(registered.model));
    } else if (metadata.architecture == "Sequential") {
        auto registered = registry_.load_sequential(model_id, version);
        instance = std::make_unique<NativeRuntimeModel>(
            std::move(registered.metadata), std::move(registered.model));
    } else {
        throw std::runtime_error("Unsupported native runtime architecture: " + metadata.architecture);
    }

    instance->load();
    models_.emplace(model_id, std::move(instance));
}

void ModelRuntime::start(const std::string& model_id) {
    std::lock_guard lock(mutex_);
    const auto it = models_.find(model_id);
    if (it == models_.end()) throw std::out_of_range("Model is not loaded: " + model_id);
    if (it->second->state() == ModelState::Running) return;
    it->second->load();
    // Loading prepares the adapter; this transition begins inference service.
    auto* native = dynamic_cast<NativeRuntimeModel*>(it->second.get());
    if (!native) throw std::logic_error("Runtime model does not support native execution");
    native->start_execution();
}

void ModelRuntime::stop(const std::string& model_id) {
    std::lock_guard lock(mutex_);
    const auto it = models_.find(model_id);
    if (it == models_.end()) return;
    it->second->stop();
}

bool ModelRuntime::unload(const std::string& model_id) {
    std::lock_guard lock(mutex_);
    const auto it = models_.find(model_id);
    if (it == models_.end()) return false;
    it->second->stop();
    models_.erase(it);
    return true;
}

Tensor ModelRuntime::infer(const std::string& model_id, const Tensor& input) {
    std::lock_guard lock(mutex_);
    const auto it = models_.find(model_id);
    if (it == models_.end()) throw std::out_of_range("Model is not loaded: " + model_id);
    return it->second->infer(input);
}

ModelState ModelRuntime::state(const std::string& model_id) const {
    std::lock_guard lock(mutex_);
    const auto it = models_.find(model_id);
    if (it == models_.end()) throw std::out_of_range("Model is not loaded: " + model_id);
    return it->second->state();
}

RuntimeModelInfo ModelRuntime::describe(const std::string& model_id) const {
    std::lock_guard lock(mutex_);
    const auto it = models_.find(model_id);
    if (it == models_.end()) throw std::out_of_range("Model is not loaded: " + model_id);
    return {it->second->metadata(), it->second->input_shape(),
            it->second->output_shape(), it->second->state()};
}

std::vector<std::string> ModelRuntime::loaded_models() const {
    std::lock_guard lock(mutex_);
    std::vector<std::string> result;
    result.reserve(models_.size());
    for (const auto& [id, model] : models_) {
        (void)model;
        result.push_back(id);
    }
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace nexcomp::models
