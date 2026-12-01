#include <jewel/core/binding.hpp>

namespace jewel {

std::string_view toString(BindingMode mode) noexcept {
    switch (mode) {
    case BindingMode::OneWay:
        return "OneWay";
    case BindingMode::TwoWay:
        return "TwoWay";
    case BindingMode::OneTime:
        return "OneTime";
    case BindingMode::OneWayToSource:
        return "OneWayToSource";
    }
    return "Unknown";
}

} // namespace jewel
