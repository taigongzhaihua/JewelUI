#pragma once

#include <jewel/core/export.hpp>

namespace jewel::detail {

using AssertionSink = void (*)(const char* expression, const char* file, int line,
                               const char* function);

/// Test-only hook: replaces the default assertion sink (log + abort) for the
/// current process. Passing nullptr restores the default behaviour.
JEWEL_API void setAssertionSink(AssertionSink sink) noexcept;

} // namespace jewel::detail
