#include <jewel/core/version.hpp>

namespace jewel {

std::string_view versionString() noexcept {
    return JEWEL_VERSION_STRING;
}

} // namespace jewel
