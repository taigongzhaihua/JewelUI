#pragma once

#include <exception>

#include <jewel/core/export.hpp>

namespace jewel::detail {

using UnhandledExceptionHandler = void (*)(std::exception_ptr error);

/// Test-only hook: replaces the default unhandled-exception handler (log at
/// Error) for the current process. Passing nullptr restores the default.
JEWEL_API void setUnhandledExceptionHandler(UnhandledExceptionHandler handler) noexcept;

} // namespace jewel::detail
