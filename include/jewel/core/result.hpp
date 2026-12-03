#pragma once

/// @file
/// @brief 可恢复错误 `Error` 与值/错误容器 `Result<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 可恢复错误的分类。
enum class ErrorCode {
    InvalidArgument, ///< 参数不合法。
    InvalidHandle,   ///< 句柄为空或已失效。
    NotFound,        ///< 请求的资源不存在。
    IoError,         ///< 读写失败。
    ParseError,      ///< 数据格式无法解析。
    Unsupported,     ///< 当前后端不支持该操作。
    OutOfMemory,     ///< 内存或显存不足。
    DeviceLost,      ///< GPU 设备丢失。
    Cancelled,       ///< 操作已取消。
    Internal         ///< 未归类的内部错误。
};

/// @brief 错误分类的可读名称。
/// @param[in] code 目标分类。
/// @return 分类名称，例如 `"NotFound"`；未知值返回 `"Unknown"`。
JEWEL_API std::string_view toString(ErrorCode code) noexcept;

/// @brief 可恢复失败。
///
/// 也可以作为异常抛出：未处理的错误会在
/// `Application::onUnhandledException` 中以 `std::exception` 出现。
struct JEWEL_API Error : std::exception {
    ErrorCode code = ErrorCode::Internal; ///< 错误分类。
    std::string message;                   ///< 面向开发者的错误描述。

    /// @brief 构造内部错误，消息为空。
    Error() = default;

    /// @brief 构造指定分类与消息的错误。
    /// @param[in] code 错误分类。
    /// @param[in] message 错误描述。
    Error(ErrorCode code, std::string message) : code(code), message(std::move(message)) {}

    /// @brief 错误描述。
    /// @return 消息的 C 字符串，生命周期与错误对象一致。
    const char* what() const noexcept override { return message.c_str(); }
};

/// @brief 编程错误：空句柄解引用、错误线程、非法参数。
///
/// 这类错误不通过 `Result` 传递，属于调用方违反契约。
class JEWEL_API LogicError : public std::logic_error {
public:
    /// @brief 以给定消息构造编程错误。
    /// @param[in] message 错误描述。
    explicit LogicError(const std::string& message) : std::logic_error(message) {}
};

/// @brief 操作在请求取消后仍被观察时抛出的异常。
class JEWEL_API OperationCancelled : public std::exception {
public:
    /// @brief 构造取消异常。
    /// @param[in] message 错误描述。
    explicit OperationCancelled(std::string message = "operation cancelled")
        : message_(std::move(message)) {}

    /// @brief 取消原因。
    /// @return 消息的 C 字符串，生命周期与异常对象一致。
    const char* what() const noexcept override { return message_.c_str(); }

private:
    std::string message_;
};

/// @brief `Result` 与错误转换的内部支撑。
namespace detail {

/// @brief 对错误结果调用 `value()` 时抛出 `LogicError`。
/// @tparam T 结果的值类型。
/// @param[in] self 被误用的结果。
/// @throws LogicError 总是抛出，消息包含错误分类与描述。
template <class T>
[[noreturn]] void throwResultMisuse(const T& self) {
    throw LogicError(std::string("Result misuse: ") + std::string(toString(self.error().code)) +
                     ": " + self.error().message);
}

} // namespace detail

/// @brief 要么持有值、要么持有 `Error` 的结果类型，语义类似 `std::expected`。
///
/// @tparam T 成功时的值类型；不得为引用。
/// @par 生命周期
/// 按值持有 `T` 或 `Error`；复制与移动语义由成员类型决定。
template <class T>
class Result {
    static_assert(!std::is_reference_v<T>, "Result<T> stores T by value");

public:
    /// @brief 成功值的类型。
    using value_type = T;

    /// @brief 错误的类型。
    using error_type = Error;

    /// @brief 构造成功结果。
    /// @param[in] value 成功值。
    Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}

    /// @brief 构造失败结果。
    /// @param[in] error 错误。
    Result(Error error) : storage_(std::in_place_index<1>, std::move(error)) {}

    /// @brief 判断结果是否持有值。
    /// @return 成功时为 `true`。
    bool hasValue() const noexcept { return storage_.index() == 0; }

    /// @brief 判断结果是否持有值。
    /// @return 成功时为 `true`。
    explicit operator bool() const noexcept { return hasValue(); }

    /// @brief 访问成功值。
    /// @return 成功值的引用。
    /// @throws LogicError 结果持有错误时。
    T& value() & { return valueRef(); }

    /// @brief 访问成功值。
    /// @return 成功值的常量引用。
    /// @throws LogicError 结果持有错误时。
    const T& value() const& { return valueRef(); }

    /// @brief 移出成功值。
    /// @return 成功值的右值引用。
    /// @throws LogicError 结果持有错误时。
    T&& value() && { return std::move(valueRef()); }

    /// @brief 访问错误。
    /// @return 错误的常量引用。
    /// @throws LogicError 结果持有值时。
    const Error& error() const& { return errorRef(); }

    /// @brief 访问成功值。
    /// @return 成功值的引用。
    /// @throws LogicError 结果持有错误时。
    T& operator*() & { return valueRef(); }

    /// @brief 访问成功值。
    /// @return 成功值的常量引用。
    /// @throws LogicError 结果持有错误时。
    const T& operator*() const& { return valueRef(); }

    /// @brief 访问成功值的成员。
    /// @return 成功值的指针。
    /// @throws LogicError 结果持有错误时。
    T* operator->() { return &valueRef(); }

    /// @brief 访问成功值的成员。
    /// @return 成功值的常量指针。
    /// @throws LogicError 结果持有错误时。
    const T* operator->() const { return &valueRef(); }

    /// @brief 成功时返回值，否则返回回退值。
    /// @tparam U 回退值类型，必须可转换为 `T`。
    /// @param[in] fallback 失败时使用的回退值。
    /// @return 成功值或回退值。
    template <class U>
    T valueOr(U&& fallback) const& {
        return hasValue() ? std::get<0>(storage_) : static_cast<T>(std::forward<U>(fallback));
    }

    /// @brief 成功时移出值，否则返回回退值。
    /// @tparam U 回退值类型，必须可转换为 `T`。
    /// @param[in] fallback 失败时使用的回退值。
    /// @return 成功值或回退值。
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

/// @brief 无成功值的 `Result` 特化。
template <>
class Result<void> {
public:
    /// @brief 成功值的类型为 `void`。
    using value_type = void;

    /// @brief 错误的类型。
    using error_type = Error;

    /// @brief 构造成功结果。
    Result() noexcept = default;

    /// @brief 构造失败结果。
    /// @param[in] error 错误。
    Result(Error error) : error_(std::move(error)) {}

    /// @brief 判断结果是否成功。
    /// @return 成功时为 `true`。
    bool hasValue() const noexcept { return !error_.has_value(); }

    /// @brief 判断结果是否成功。
    /// @return 成功时为 `true`。
    explicit operator bool() const noexcept { return hasValue(); }

    /// @brief 确认结果成功；没有值可返回。
    /// @throws LogicError 结果持有错误时。
    void value() const {
        if (!hasValue()) {
            detail::throwResultMisuse(*this);
        }
    }

    /// @brief 访问错误。
    /// @return 错误的常量引用。
    /// @throws LogicError 结果成功时。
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
