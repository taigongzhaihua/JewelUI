#include <jewel/ui/property_key.hpp>

namespace jewel {

// Out of line so the vtable and type information live in one translation unit
// instead of once per key declaration.
PropertyKeyBase::~PropertyKeyBase() = default;

} // namespace jewel
