#include <jewel/ui/property_descriptor.hpp>

namespace jewel {

// Out of line so the vtable and type information live in one translation unit
// instead of once per key declaration.
PropertyDescriptorBase::~PropertyDescriptorBase() = default;

} // namespace jewel
