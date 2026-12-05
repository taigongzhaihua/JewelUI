#include <jewel/core/result.hpp>

namespace jewel {

std::string_view toString(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::InvalidArgument:
        return "InvalidArgument";
    case ErrorCode::InvalidHandle:
        return "InvalidHandle";
    case ErrorCode::NotFound:
        return "NotFound";
    case ErrorCode::IoError:
        return "IoError";
    case ErrorCode::ParseError:
        return "ParseError";
    case ErrorCode::Unsupported:
        return "Unsupported";
    case ErrorCode::OutOfMemory:
        return "OutOfMemory";
    case ErrorCode::DeviceLost:
        return "DeviceLost";
    case ErrorCode::Cancelled:
        return "Cancelled";
    case ErrorCode::Internal:
        return "Internal";
    }
    return "Unknown";
}

namespace detail {

void throwResultMisuse(const Error& error) {
    throw LogicError(std::string("Result misuse: ") + std::string(toString(error.code)) + ": " +
                     error.message);
}

} // namespace detail

} // namespace jewel
