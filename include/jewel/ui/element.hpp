#pragma once

/// @file
/// @brief 声明式控件树的不可变快照 `Element`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace jewel {

/// @brief 元素数据的内部访问入口。
namespace detail {
/// @brief 元素的类型擦除载荷。
struct ElementData;

/// @brief 读取与复制元素私有数据的访问器。
class ElementAccess;
} // namespace detail

/// @brief 声明式控件树中一个控件的不可变描述。
///
/// 元素是共享载荷的廉价值，因此重建的树可以在旧树仍被读取时交给另一个
/// 线程。无效元素表示“没有内容”，挂载阶段会跳过。派生新声明请使用
/// `properties.hpp` 中的管道，例如 `base | properties::Key << "other"`。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// 复制共享载荷；最后一个句柄销毁时释放。
class JEWEL_API Element {
public:
    /// @brief 构造无效元素。
    Element() noexcept = default;

    /// @brief 判断元素是否有效。
    /// @return 默认构造的元素返回 `false`。
    bool isValid() const noexcept { return data_ != nullptr; }

    /// @brief 元素描述的控件类型。
    /// @return 控件类型标识。
    TypeId type() const noexcept;

    /// @brief 同级之间的稳定身份。
    /// @return 键；控件未设置时为空。
    std::string_view key() const noexcept;

    /// @brief 子元素。
    /// @return 按声明顺序排列的子元素。
    std::span<const Element> children() const noexcept;

    /// @brief 产生此元素的控件的属性版本。
    /// @return 属性版本号。
    std::uint64_t version() const noexcept;

    /// @brief 元素在控件模板中的部件名。
    ///
    /// 未设置时为空（设计 05 §7.3）；`Control::part<T>()` 用它查找挂载的
    /// 控件。
    /// @return 部件名。
    std::string_view part() const noexcept;

    /// @brief 元素携带的命令。
    /// @return 命令指针；未携带时返回 `nullptr`。
    const Command* command() const noexcept;

    /// @brief 比较两个元素是否描述同一快照。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 共享同一载荷时为 `true`。
    friend bool operator==(const Element& lhs, const Element& rhs) noexcept {
        return lhs.data_ == rhs.data_;
    }

    /// @brief 比较两个元素是否描述不同快照。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 载荷不同时为 `true`。
    friend bool operator!=(const Element& lhs, const Element& rhs) noexcept {
        return !(lhs == rhs);
    }

private:
    friend class detail::ElementAccess;
    std::shared_ptr<const detail::ElementData> data_;
};

} // namespace jewel
