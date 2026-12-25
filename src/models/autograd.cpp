#include "nexcomp/models/autograd.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <utility>

namespace nexcomp::models {

struct AutogradNode {
    Tensor value;
    Tensor gradient;
    bool requires_gradient{false};
    bool has_gradient{false};
    std::vector<std::pair<std::shared_ptr<AutogradNode>,
        std::function<Tensor(const Tensor&)>>> parents;
};

namespace {
void require_valid(const Variable& value) {
    if (!value.node_) throw std::invalid_argument("Autograd variable is empty");
}
}
