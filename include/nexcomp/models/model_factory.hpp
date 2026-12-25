#pragma once

#include "nexcomp/models/model.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace nexcomp::models {

class ModelError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

using ModelPtr = std::shared_ptr<IModel>;

// Central ownership boundary for model instances. Concrete architecture
// builders and persistent registry plug into this API in later stages.
class ModelFactoryCore {
public:
    [[nodiscard]] ModelPtr attach(ModelPtr model) {
        if (!model) throw ModelError("Cannot attach a null model");
        const auto& id = model->metadata().id;
        if (id.empty()) throw ModelError("Model id cannot be empty");
        for (const auto& existing : models_) {
            if (existing->metadata().id == id)
                throw ModelError("A model with this id is already attached: " + id);
        }
        models_.push_back(std::move(model));
        return models_.back();
    }

    [[nodiscard]] ModelPtr find(const std::string& id) const {
        for (const auto& model : models_)
            if (model->metadata().id == id) return model;
        return {};
    }

    [[nodiscard]] bool detach(const std::string& id) {
        for (auto it = models_.begin(); it != models_.end(); ++it) {
            if ((*it)->metadata().id == id) {
                (*it)->stop();
                models_.erase(it);
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] const std::vector<ModelPtr>& models() const noexcept { return models_; }

private:
    std::vector<ModelPtr> models_;
};

} // namespace nexcomp::models
