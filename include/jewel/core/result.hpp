#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include <jewel/core/export.hpp>
#include <jewel/core/log.hpp>

namespace jewel {

enum class ErrorCode {
    InvalidArgument,
    InvalidHandle,
    NotFound,
    IoError,
    ParseError,
    Unsupported,
    OutOfMemory,
    DeviceLost,
    Cancelled,
    Internal
};

JEWEL_API std::string_view toString(ErrorCode code) noexcept;

/// Recoverable failure. Also throwable: unhandled errors surface as
/// std::exception in Application::onUnhandledException.
struct JEWEL_API Error : std::exception {
    ErrorCode code = ErrorCode::Internal;
    std::string message;

    Error() = default;
    Error(ErrorCode code, std::string message) : code(code), message(std::move(message)) {}

    const char* what() const noexcept override { return message.c_str(); }
};

/// Programming error: empty handle use, wrong thread, invalid argument. These
/// never travel through Result.
class JEWEL_API LogicError : public std::logic_error {
public:
    explicit LogicError(const std::string& message) : std::logic_error(message) {}
};

/// Thrown when work is observed after its cancellation was requested.
class JEWEL_API OperationCancelled : public std::exception {
public:
    explicit OperationCancelled(std::string message = "operation cancelled")
        : message_(std::move(message)) {}

    const char* what() const noexcept override { return message_.c_str(); }

private:
    std::string message_;
};

namespace detail {

template <class T>
[[noreturn]] void throwResultMisuse(const T& self) {
    throw LogicError(std::string("Result misuse: ") + std::string(toString(self.error().code)) +
                     ": " + self.error().message);
}

} // namespace detail

/// Either a value or an Error, mirroring std::expected.
template <class T>
class Result {
    static_assert(!std::is_reference_v<T>, "Result<T> stores T by value");

public:
    using value_type = T;
    using error_type = Error;

    Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}
    Result(Error error) : storage_(std::in_place_index<1>, std::move(error)) {}

    bool hasValue() const noexcept { return storage_.index() == 0; }
    explicit operator bool() const noexcept { return hasValue(); }

    T& value() & { return valueRef(); }
    const T& value() const& { return valueRef(); }
    T&& value() && { return std::move(valueRef()); }

    const Error& error() const& { return errorRef(); }

    T& operator*() & { return valueRef(); }
    const T& operator*() const& { return valueRef(); }

    T* operator->() { return &valueRef(); }
    const T* operator->() const { return &valueRef(); }

    template <class U>
    T valueOr(U&& fallback) const& {
        return hasValue() ? std::get<0>(storage_) : static_cast<T>(std::forward<U>(fallback));
    }

    template <class U>
    T valueOr(U&& fallback) && {
        return hasValue() ? std::move(std::get<0>(storage_))
                          : static_cast<T>(std::forward<U>(fallback));
    }

private:
    T& valueRef() {
        if (!hasValue()) {
            detail::throwResultMisuse(*this);
        }
        return std::get<0>(storage_);
    }

    const T& valueRef() const {
        if (!hasValue()) {
            detail::throwResultMisuse(*this);
        }
        return std::get<0>(storage_);
    }

    const Error& errorRef() const {
        if (hasValue()) {
            throw LogicError("Result misuse: error() called on a successful result");
        }
        return std::get<1>(storage_);
    }

    std::variant<T, Error> storage_;
};

template <>
class Result<void> {
public:
    using value_type = void;
    using error_type = Error;

    Result() noexcept = default;
    Result(Error error) : error_(std::move(error)) {}

    bool hasValue() const noexcept { return !error_.has_value(); }
    explicit operator bool() const noexcept { return hasValue(); }

    void value() const {
        if (!hasValue()) {
            detail::throwResultMisuse(*this);
        }
    }

    const Error& error() const {
        if (hasValue()) {
            throw LogicError("Result misuse: error() called on a successful result");
        }
        return *error_;
    }

private:
    std::optional<Error> error_;
};

} // namespace jewel
