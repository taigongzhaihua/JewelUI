#pragma once

/// @file
/// @brief 控件属性的类型化键 `PropertyDescriptor`、类型擦除基类与属性表条目。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstdint>
#include <memory>
#include <tuple>
#include <string_view>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 前向声明控件类型。
class Widget;

/// @brief 属性绑定句柄。
/// @tparam T 绑定值的类型。
template <class T>
class Binding;

/// @brief 属性变化如何使 UI 流水线失效（设计 05 §3.4）。
///
/// 键只声明一次；每条写入路径（手写 setter、`Element` 取值、`Binding<T>` 推送）
/// 都只让这条通道失效，不影响其他通道。
enum class Invalidation : std::uint8_t {
    None,    ///< 取值不可见（缓存的几何输入、诊断信息）。
    Visual,  ///< 只影响合成：不透明度、变换、裁剪。
    Paint,   ///< 控件需要重新记录显示列表。
    Measure  ///< 取值可能改变测量尺寸，绘制随之失效。
};

namespace detail {

/// @brief 每个值类型一个标签对象，按地址区分身份。
///
/// 这与 `TypeId` 使用同一技巧；`PropertyDescriptor<T>` 会暴露它，
/// 使键永远不会把另一个类型的取值解码错。
/// @tparam T 值类型。
template <class T>
inline const char kPropertyValueTag = 0;

} // namespace detail

/// @brief 控件属性的类型擦除身份与写入路径。
///
/// 基类形态由 `Element` 保存、由协调器施加；控件声明类型化的 `PropertyDescriptor<T>` 形态。
/// 一个属性恰好对应一个键：同名两个键就是两个属性，值类型也是身份的一部分。
///
/// @par 生命周期
/// 键具有静态存储期，由控件以 `static inline` 成员声明，进程内始终有效。
/// @par 线程安全
/// 调用方负责同步；内部不加锁。
class JEWEL_API PropertyDescriptorBase {
public:
    /// @brief 禁止复制：键的身份必须唯一。
    PropertyDescriptorBase(const PropertyDescriptorBase&) = delete;

    /// @brief 禁止复制赋值：键的身份必须唯一。
    PropertyDescriptorBase& operator=(const PropertyDescriptorBase&) = delete;

    /// @brief 销毁键。
    virtual ~PropertyDescriptorBase();

    /// @brief 属性名，含所属类型前缀。
    /// @return 名字视图，例如 `"Control.Enabled"`。
    std::string_view name() const noexcept { return name_; }

    /// @brief 写入该属性时触发的失效通道。
    /// @return 失效通道。
    Invalidation invalidation() const noexcept { return invalidation_; }

    /// @brief 该键承载的值类型。
    /// @return 值类型标识。
    TypeId valueType() const noexcept { return valueType_; }

    /// @brief 写入 `value`，它必须指向 `valueType()` 类型的对象。
    /// @param[in,out] widget 接收取值的控件。
    /// @param[in] value 指向新取值的指针，类型由 `valueType()` 规定。
    /// @return 取值实际发生变化时为 `true`。
    virtual bool apply(Widget& widget, const void* value) const = 0;

    /// @brief 施加一个 `Binding<T>`：推入当前取值并订阅后续更新（设计 05 §3.4）。
    ///
    /// 订阅由控件持有；绑定被替换或控件卸载时自动解除。
    /// @param[in,out] widget 接收取值的控件。
    /// @param[in] binding 指向 `Binding<T>` 的指针。
    virtual void applyBinding(Widget& widget, const void* binding) const = 0;

    /// @brief 比较同一属性键的两次声明取值。
    ///
    /// 协调器据此区分"声明没变"与"声明改了"：没变就不写回控件，控件里由用户
    /// 交互出来的状态（例如已经输入的文本）因此不会被重建清掉。值类型没有
    /// `operator==` 的键返回 `false`，退化成每次重建都写入。
    /// @param[in] lhs 指向第一个取值，类型由 `valueType()` 规定。
    /// @param[in] rhs 指向第二个取值，类型由 `valueType()` 规定。
    /// @return 两个取值相等时为 `true`。
    virtual bool equals(const void* lhs, const void* rhs) const = 0;

protected:
    /// @brief 由派生键构造。
    /// @param[in] name 属性名。
    /// @param[in] valueType 值类型标识。
    /// @param[in] invalidation 写入时触发的失效通道。
    PropertyDescriptorBase(std::string_view name, TypeId valueType, Invalidation invalidation) noexcept
        : name_(name), valueType_(valueType), invalidation_(invalidation) {}

private:
    std::string_view name_;
    TypeId valueType_;
    Invalidation invalidation_;
};

/// @brief `Element` 中的一个属性：立即取值，或挂载时解析的绑定。
///
/// 两种载荷都是类型擦除且共享的，因此复制元素开销很小；只有 `key` 知道类型，
/// 也只有它负责解码。
struct PropertyEntry {
    const PropertyDescriptorBase* key = nullptr; ///< 属性键；静态存储，始终有效。
    std::shared_ptr<const void> value; ///< 类型化的 `T`；立即取值时设置。
    std::shared_ptr<const void> binding; ///< 类型化的 `Binding<T>`；被绑定时设置。

    /// @brief 该条目是否为绑定。
    /// @return 携带绑定时为 `true`。
    bool isBinding() const noexcept { return binding != nullptr; }
};

/// @brief 类型化属性键：属性写入、读取与绑定路径的唯一落点。
///
/// 控件为每个属性声明一个键，setter 只需调用 `widget.setProperty(kText, value)`，
/// 因此绑定推送与链式 setter 不会分叉。`binder` 把 `Binding<T>` 转成写入；
/// 它以函数指针形式提供，使本头文件不必依赖 `Widget` 与 `Binding`
/// （任何头文件都能声明键）。
///
/// @tparam T 属性的值类型。
/// @par 生命周期
/// 键是静态存储期常量，进程内始终有效，且不持有控件。
/// @par 线程安全
/// 调用方负责同步；内部不加锁。
template <class T>
class PropertyDescriptor : public PropertyDescriptorBase {
public:
    /// @brief 写入函数：返回取值是否发生变化。
    using Applier = bool (*)(Widget& widget, const T& value);

    /// @brief 读取函数。
    using Reader = T (*)(const Widget& widget);

    /// @brief 绑定函数：把 `Binding<T>` 接到控件上。
    using Binder = void (*)(Widget& widget, const PropertyDescriptor<T>& key, const Binding<T>& binding);

    /// @brief 构造属性键。
    /// @param[in] name 属性名，含所属类型前缀。
    /// @param[in] apply 写入函数。
    /// @param[in] read 读取函数。
    /// @param[in] binder 绑定函数。
    /// @param[in] invalidation 写入时触发的失效通道。
    constexpr PropertyDescriptor(std::string_view name,
                          Applier apply,
                          Reader read,
                          Binder binder,
                          Invalidation invalidation) noexcept
        : PropertyDescriptorBase(name, TypeId(&detail::kPropertyValueTag<T>), invalidation), apply_(apply),
          read_(read), binder_(binder) {}

    /// @brief 类型擦除写入。
    ///
    /// 只有写入真正改变取值时才上报通知。
    /// @param[in,out] widget 接收取值的控件。
    /// @param[in] value 指向 `T` 的指针。
    /// @return 取值发生变化时为 `true`。
    bool apply(Widget& widget, const void* value) const override {
        return write(widget, *static_cast<const T*>(value));
    }

    /// @brief 类型擦除绑定。
    /// @param[in,out] widget 接收取值的控件。
    /// @param[in] binding 指向 `Binding<T>` 的指针。
    void applyBinding(Widget& widget, const void* binding) const override {
        binder_(widget, *this, *static_cast<const Binding<T>*>(binding));
    }

    /// @brief 类型擦除比较。
    ///
    /// 值类型没有 `operator==` 时退化成"不相等"，协调器因此照旧每次重建都写入。
    /// @param[in] lhs 指向第一个 `T`。
    /// @param[in] rhs 指向第二个 `T`。
    /// @return 两个取值相等时为 `true`。
    bool equals(const void* lhs, const void* rhs) const override {
        if (lhs == nullptr || rhs == nullptr) {
            return lhs == rhs;
        }
        if constexpr (requires(const T& a, const T& b) { static_cast<bool>(a == b); }) {
            return static_cast<bool>(*static_cast<const T*>(lhs) == *static_cast<const T*>(rhs));
        } else {
            return false;
        }
    }

    /// @brief 通过键的唯一写入路径写入取值。
    ///
    /// setter、`Element` 取值与绑定都调用这里，因此都无法绕过失效通知。
    /// @param[in,out] widget 接收取值的控件。
    /// @param[in] value 新取值。
    /// @return 取值实际发生变化时为 `true`。
    virtual bool write(Widget& widget, const T& value) const { return apply_(widget, value); }

    /// @brief 读取 `widget` 上该属性的当前取值；协调器用它做快照。
    /// @param[in] widget 待读取的控件。
    /// @return 当前取值。
    virtual T read(const Widget& widget) const { return read_(widget); }

private:
    Applier apply_;
    Reader read_;
    Binder binder_;
};

/// @brief 属性绑定与键构造的内部辅助。
namespace detail {

/// @brief 让一组属性共享不可变元组的生命周期。
/// @tparam T 各属性的值类型。
/// @param[in,out] properties 接收快照的属性表。
/// @param[in] snapshot 按声明顺序保存的值。
/// @param[in] keys 对应的描述符。
template <class... T>
void appendSnapshot(std::vector<PropertyEntry>& properties,
                    const std::shared_ptr<const std::tuple<T...>>& snapshot,
                    const PropertyDescriptor<T>&... keys) {
    std::apply([&](const auto&... values) {
        (properties.push_back(PropertyEntry{
             &keys, std::shared_ptr<const void>(snapshot, std::addressof(values)), nullptr}), ...);
    }, *snapshot);
}

/// @brief 按声明顺序读取属性，与绑定和观察者共用读取器。
/// @tparam T 各属性的值类型。
/// @param[in] widget 控件构建器。
/// @param[in,out] properties 接收快照的属性表。
/// @param[in] keys 按写入顺序排列的描述符。
template <class... T>
void snapshotProperties(const Widget& widget, std::vector<PropertyEntry>& properties,
                        const PropertyDescriptor<T>&... keys) {
    using Values = std::tuple<T...>;
    const auto snapshot = std::make_shared<const Values>(Values{keys.read(widget)...});
    appendSnapshot(properties, snapshot, keys...);
}

/// @brief 前向声明普通键共用的绑定函数（设计 05 §3.4）。
///
/// 定义在 `widget.hpp`，那里 `Widget` 与 `Binding` 是完整类型；键只需要它的地址，
/// 因此此处的声明就够用，并让本头文件保持无依赖。
/// @tparam T 属性的值类型。
/// @param[in,out] widget 接收取值的控件。
/// @param[in] key 被绑定的键。
/// @param[in] binding 绑定句柄。
/// @return 无返回值；绑定通过订阅的副作用生效。
template <class T>
void bindPropertyThrough(Widget& widget, const PropertyDescriptor<T>& key, const Binding<T>& binding);

/// @brief 由控件的原始读写函数构造 `PropertyDescriptor<T>`。
///
/// 控件只声明一次原始访问器，随后每个属性写一行：
///
/// @code{.cpp}
/// static inline const PropertyDescriptor<std::string> TextProperty =
///     makeProperty<std::string, TextBlock, &TextBlock::writeText, &TextBlock::text>(
///         "TextBlock.Text", Invalidation::Measure);
/// @endcode
///
/// 适配器是无捕获 lambda，因此可以转换成 `PropertyDescriptor<T>` 保存的普通函数指针；
/// `Write` 与 `Read` 以模板实参传入，因为无捕获 lambda 不能使用局部变量。
/// 这样键声明不必为每个属性写胶水代码，同时仍然只有一条写入路径。
///
/// `Read` 必须按值返回（`T () const`）：返回 `const T&` 的读取函数需要一个按值
/// 返回的姊妹函数（`textValue()`），控件因此保留了一个。
/// @tparam T 属性的值类型。
/// @tparam Self 声明该属性的控件类型。
/// @tparam Write 指向控件写入成员函数的指针。
/// @tparam Read 指向控件读取成员函数的指针，必须按值返回。
/// @tparam const `Read` 签名中的 `const` 限定符，不是独立的模板参数。
/// @param[in] name 属性名，含所属类型前缀。
/// @param[in] invalidation 写入时触发的失效通道。
/// @return 构造出的属性键。
template <class T, class Self, void (Self::*Write)(T), T (Self::*Read)() const>
constexpr PropertyDescriptor<T> makeProperty(std::string_view name, Invalidation invalidation) {
    constexpr auto applier = +[](Widget& widget, const T& value) -> bool {
        auto& self = static_cast<Self&>(widget);
        const bool changed = !((self.*Read)() == value);
        (self.*Write)(value);
        return changed;
    };
    constexpr auto reader =
        +[](const Widget& widget) -> T { return (static_cast<const Self&>(widget).*Read)(); };
    return PropertyDescriptor<T>{name, applier, reader, &detail::bindPropertyThrough<T>, invalidation};
}

} // namespace detail

/// @brief 向属性表追加一个立即取值（设计 05 §3.4）。
///
/// 构建器用它让属性较多的控件只填充一个 vector，而不是每个属性都复制一次元素。
/// @tparam T 属性的值类型。
/// @param[in,out] properties 属性表，取值追加到末尾。
/// @param[in] key 属性键。
/// @param[in] value 取值，按值复制进共享载荷。
template <class T>
void addProperty(std::vector<PropertyEntry>& properties, const PropertyDescriptor<T>& key, T value) {
    properties.push_back(PropertyEntry{&key, std::make_shared<const T>(std::move(value)), nullptr});
}

} // namespace jewel
