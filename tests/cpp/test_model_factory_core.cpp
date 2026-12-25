#include "nexcomp/models/model_factory.hpp"

#include <cassert>
#include <memory>
#include <stdexcept>
#include <vector>

class TestModel final : public nexcomp::models::IModel {
public:
    TestModel() {
        metadata_.id = "test-model";
        metadata_.name = "Test Model";
        metadata_.task = "unit-test";
        metadata_.architecture = "test";
    }

    const nexcomp::models::ModelMetadata& metadata() const noexcept override { return metadata_; }
    const std::vector<std::size_t>& input_shape() const noexcept override { return input_; }
    const std::vector<std::size_t>& output_shape() const noexcept override { return output_; }
    nexcomp::models::ModelState state() const noexcept override { return state_; }
    void load() override { state_ = nexcomp::models::ModelState::Ready; }
    void stop() noexcept override { state_ = nexcomp::models::ModelState::Stopped; }
    nexcomp::models::Tensor infer(const nexcomp::models::Tensor& input) override {
        if (state_ != nexcomp::models::ModelState::Ready)
            throw nexcomp::models::ModelError("Model is not ready");
        return input;
    }

private:
    nexcomp::models::ModelMetadata metadata_;
    std::vector<std::size_t> input_{2};
    std::vector<std::size_t> output_{2};
    nexcomp::models::ModelState state_{nexcomp::models::ModelState::Created};
};

int main() {
    nexcomp::models::ModelFactoryCore factory;
    auto model = std::make_shared<TestModel>();
    auto attached = factory.attach(model);
    assert(attached == model);
    assert(factory.find("test-model") == model);
    assert(factory.models().size() == 1);

    bool duplicate_error = false;
    try { (void)factory.attach(std::make_shared<TestModel>()); }
    catch (const nexcomp::models::ModelError&) { duplicate_error = true; }
    assert(duplicate_error);

    model->load();
    const auto output = model->infer(nexcomp::models::Tensor({2}, {3.0F, 4.0F}));
    assert(output[1] == 4.0F);

    assert(factory.detach("test-model"));
    assert(model->state() == nexcomp::models::ModelState::Stopped);
    assert(!factory.find("test-model"));
    assert(!factory.detach("missing"));
    return 0;
}
