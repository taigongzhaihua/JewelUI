#pragma once

/// @file
/// @brief 声明式元素 `Element` 与附加布局属性。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/property_key.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 元素数据的内部访问入口。
namespace detail {
/// @brief 元素的类型擦除载荷。
struct ElementData;

/// @brief 读取与复制元素私有数据的访问器。
class ElementAccess;
} // namespace detail

/// @brief 绑定句柄的前向声明。
/// @tparam T 值类型。
template <class T>
class Binding;

/// @brief 附加布局属性携带的值（`Grid::row`、`Canvas::left` 等）。
///
/// 可承载整数（轨道下标、跨度或枚举底层值）、实数（DIP 偏移与毫秒数）与字符串
/// （提示文字一类文本配置）。值保持可比较，使携带相同附加属性的重建声明不会造成失效。
class AttachedValue {
public:
    /// @brief 构造空值。
    constexpr AttachedValue() noexcept = default;

    /// @brief 构造整数值。
    /// @param[in] value 整数值。
    constexpr explicit AttachedValue(std::int64_t value) noexcept
        : integer_(value), kind_(Kind::Integer) {}

    /// @brief 构造实数值。
    /// @param[in] value 实数值，通常为 DIP 偏移。
    constexpr explicit AttachedValue(float value) noexcept : real_(value), kind_(Kind::Real) {}

    /// @brief 构造字符串值。
    /// @param[in] value 字符串值。
    explicit AttachedValue(std::string value)
        : text_(std::make_shared<const std::string>(std::move(value))), kind_(Kind::String) {}

    /// @brief 判断是否为空值。
    /// @return 未携带值时为 `true`。
    bool isEmpty() const noexcept { return kind_ == Kind::Empty; }

    /// @brief 判断是否携带整数。
    /// @return 类型为整数时为 `true`。
    bool isInteger() const noexcept { return kind_ == Kind::Integer; }

    /// @brief 判断是否携带实数。
    /// @return 类型为实数时为 `true`。
    bool isReal() const noexcept { return kind_ == Kind::Real; }

    /// @brief 判断是否携带字符串。
    /// @return 类型为字符串时为 `true`。
    bool isString() const noexcept { return kind_ == Kind::String; }

    /// @brief 读取整数值。
    /// @param[in] fallback 不是整数时返回的回退值。
    /// @return 整数值或回退值。
    std::int64_t asInteger(std::int64_t fallback = 0) const noexcept {
        return kind_ == Kind::Integer ? integer_ : fallback;
    }

    /// @brief 读取实数值。
    /// @param[in] fallback 不是实数时返回的回退值。
    /// @return 实数值或回退值。
    float asReal(float fallback = 0.0f) const noexcept {
        return kind_ == Kind::Real ? static_cast<float>(real_) : fallback;
    }

    /// @brief 读取字符串值。
    /// @param[in] fallback 不是字符串时返回的回退值。
    /// @return 字符串视图或回退值。
    std::string_view asString(std::string_view fallback = {}) const noexcept {
        return kind_ == Kind::String && text_ != nullptr ? std::string_view(*text_) : fallback;
    }

    /// @brief 比较两个附加值的类型与内容。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 类型与内容都相同为 `true`。
    friend bool operator==(const AttachedValue& lhs, const AttachedValue& rhs) {
        if (lhs.kind_ != rhs.kind_) {
            return false;
        }
        switch (lhs.kind_) {
        case Kind::Empty:
            return true;
        case Kind::Integer:
            return lhs.integer_ == rhs.integer_;
        case Kind::Real:
            return lhs.real_ == rhs.real_;
        case Kind::String:
            return lhs.text_ == rhs.text_ ||
                   (lhs.text_ != nullptr && rhs.text_ != nullptr && *lhs.text_ == *rhs.text_);
        }
        return false;
    }

private:
    enum class Kind : std::uint8_t { Empty, Integer, Real, String };

    Kind kind_ = Kind::Empty;
    std::int64_t integer_ = 0;
    double real_ = 0.0;
    std::shared_ptr<const std::string> text_;
};

/// @brief 声明式控件树中一个控件的不可变描述。
///
/// 元素是共享载荷的廉价值，因此重建的树可以在旧树仍被读取时交给另一个
/// 线程。无效元素表示“没有内容”，挂载阶段会跳过。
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

    /// @brief 复制并替换键，其余内容共享。
    /// @param[in] key 新键。
    /// @return 新元素。
    Element withKey(std::string_view key) const;

    /// @brief 复制并命名模板部件。
    ///
    /// 名称随元素传递，因此模板在实例化前就可以被检查。
    /// @param[in] name 部件名。
    /// @return 新元素。
    Element withPart(std::string_view name) const;

    /// @brief 复制并携带一个属性值（设计 05 §3.4）。
    ///
    /// 重复调用会累积；同一键的第二次调用覆盖第一次。
    /// @tparam T 属性值类型。
    /// @param[in] key 属性键。
    /// @param[in] value 属性值。
    /// @return 新元素。
    template <class T>
    Element withProperty(const PropertyKey<T>& key, T value) const {
        return withPropertyValue(key, std::make_shared<const T>(std::move(value)));
    }

    /// @brief 复制并携带一个属性绑定。
    ///
    /// 协调器会推送当前值并订阅；控件挂载期间由它持有订阅。
    /// @tparam T 属性值类型。
    /// @param[in] key 属性键。
    /// @param[in] binding 属性绑定。
    /// @return 新元素。
    template <class T>
    Element withBinding(const PropertyKey<T>& key, Binding<T> binding) const {
        return withBindingValue(key, std::make_shared<const Binding<T>>(std::move(binding)));
    }

    /// @brief 复制并携带一个附加布局属性。
    ///
    /// 容器用它给子元素附加 `Grid::row`/`Dock::side`/`Canvas::left`；协调器
    /// 把附加属性写回已挂载的子控件。
    /// @param[in] property 附加属性标识。
    /// @param[in] value 附加属性值。
    /// @return 新元素。
    Element withAttached(TypeId property, AttachedValue value) const;

    /// @brief 复制并携带一个命令。
    ///
    /// 控件挂载时接收该命令（设计 05 §7.5）。命令属于行为，因此不进入属性表。
    /// @param[in] command 命令。
    /// @return 新元素。
    Element withCommand(Command command) const;

    /// @brief 元素携带的命令。
    /// @return 命令指针；未携带时返回 `nullptr`。
    const Command* command() const noexcept;

    /// @brief 读取附加布局属性。
    /// @param[in] property 附加属性标识。
    /// @return 属性值；未设置时为空值。
    AttachedValue attached(TypeId property) const noexcept;

    /// @brief 携带的附加属性数量。
    /// @return 附加属性数量。
    std::size_t attachmentCount() const noexcept;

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

    // `withProperty` 的类型擦除形式；实现需要复制元素数据，而公开头文件
    // 不知道其布局，因此定义在实现文件中。
    Element withPropertyValue(const PropertyKeyBase& key, std::shared_ptr<const void> value) const;
    Element withBindingValue(const PropertyKeyBase& key, std::shared_ptr<const void> binding) const;
};

} // namespace jewel
