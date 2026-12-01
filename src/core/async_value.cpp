#include <jewel/core/async_value.hpp>

namespace jewel {

std::string_view toString(AsyncState state) noexcept {
    switch (state) {
    case AsyncState::Idle:
        return "Idle";
    case AsyncState::Loading:
        return "Loading";
    case AsyncState::Success:
        return "Success";
    case AsyncState::Error:
        return "Error";
    }
    return "Unknown";
}

} // namespace jewel
