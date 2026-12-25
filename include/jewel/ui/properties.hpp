#pragma once

/// @file
/// @brief 声明式属性管道：`Element e = Button() | properties::Text << "Save";`。

#include <jewel/ui/behaviors/behavior.hpp>
#include <jewel/ui/widget.hpp>

#include <array>
#include <concepts>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

namespace jewel {

/// @brief `Children` 接受的有序子元素列表。
using Elements = std::vector<Element>;

namespace detail {

/// @brief 仅为已核对默认值与实例采集顺序的类型启用稀疏管道。
/// @tparam T 精确控件类型，不包括派生控件。
template <class T>
concept SparseControl = std::same_as<T, typename T::JewelSparseOwner>;

/// @brief 控件类型共享的默认声明及索引。
struct PropertyDefaults;

/// @brief 恢复元素的精确宿主类型。
/// @tparam C 预期控件类型。
template <class C>
struct ElementHost {};

/// @brief 独立于属性表的命令声明。
struct CommandAssignment {
    Command command; ///< 控件主动作。
};

/// @brief 待解析的强类型事件声明。
/// @tparam Resolve 查找控件事件设置方法的函数。
/// @tparam F 回调类型。
template <auto Resolve, class F>
struct EventAssignment {
    F handler; ///< 事件处理函数。
};

/// @brief 按宿主类型解析事件方法。
/// @tparam Resolve 事件方法选择函数。
template <auto Resolve>
struct EventSelector {
    static inline constexpr char tag = 0; ///< 同一事件的所有回调类型共享标识。
    /// @brief 保存回调，组合管道时检查控件和签名。
    /// @tparam F 回调类型。
    /// @param[in] handler 事件处理函数。
    /// @return 待解析的事件声明。
    template <class F>
        requires std::copy_constructible<F>
    auto operator<<(F handler) const {
        return EventAssignment<Resolve, F>{std::move(handler)};
    }
};

/// @brief 元素结构中的名称字段，不参与属性绑定。
enum class ElementName {
    Key, ///< 同级协调键。
    Part ///< 模板部件名。
};

/// @brief 按值保存的协调键或模板部件名。
struct NameAssignment {
    ElementName field; ///< 目标字段。
    std::string value; ///< 独立持有的名称。
};

/// @brief 在组合声明之前复制名称，允许单独保存修饰项。
/// @tparam V 字符串类型。
/// @param[in] field 目标名称字段。
/// @param[in] value 协调键或部件名。
/// @return 拥有名称的结构声明。
/// @throws LogicError 名称是空指针。
template <std::convertible_to<std::string_view> V>
    requires (!std::same_as<V, std::nullptr_t>)
NameAssignment operator<<(ElementName field, V value) {
    if constexpr (std::is_pointer_v<V>) {
        if (!value) {
            throw LogicError("An element name cannot be constructed from a null pointer");
        }
    }
    if constexpr (std::same_as<V, std::string>) {
        return {field, std::move(value)};
    } else {
        return {field, std::string(std::string_view(std::move(value)))};
    }
}

/// @brief 简单属性值在冻结时共享一份存储。
/// @tparam T 值类型。
template <class T>
struct PipeValue {
    const PropertyDescriptorBase* key; ///< 属性描述符。
    T value; ///< 已转换到目标类型的值。
};

/// @brief 持有控件初始快照和可编辑的属性表，不借用构建器。
class JEWEL_API PropertyPipe {
public:
    /// @brief 提取构建器声明。
    /// @param[in] widget 目标构建器。
    /// @throws LogicError 目标不是分离构建器。
    explicit PropertyPipe(const Widget& widget);

    /// @brief 按控件类型复用默认组并保留实例声明。
    /// @tparam T 已启用稀疏采集的控件类型。
    /// @param[in] widget 分离的控件构建器。
    template <SparseControl T>
    explicit PropertyPipe(const T& widget) {
        checkDetached(widget);
        if (typeid(widget) != typeid(T)) {
            collectFull(widget);
            return;
        }
        const auto& defaults = defaultsFor<T>();
        if (!beginSparse(widget, defaults)) {
            collectFull(widget);
            return;
        }
        widget.collectDeclaredValues(entries_);
        endSparse(widget, defaults);
    }

    /// @brief 每种精确类型只建立一次空构建器元数据。
    /// @tparam T 声明了有序属性表的控件。
    /// @return 共享默认声明。
    template <SparseControl T>
    static const PropertyDefaults& defaultsFor() {
        static const auto defaults = makeDefaults(T{}, T::typeTag());
        return *defaults;
    }

    /// @brief 从不可变快照派生，保留原属性表直到首次修改。
    /// @param[in] element 原元素，允许为空。
    explicit PropertyPipe(const Element& element);

    /// @brief 按控件自身的类型标识检查，不使用可能继承自基类的 typeTag。
    /// @tparam C 预期控件类型。
    /// @throws LogicError 元素为空或类型不匹配。
    template <class C>
    void requireHost() const {
        checkType(Widget::typeIdOf<C>());
    }

    /// @brief 将构建结果冻结为不可变元素。
    /// @param[in] changes 按管道顺序排列的属性声明。
    /// @return 可以独立保存的快照。
    Element finish(std::span<PropertyEntry> changes) &&;

    /// @brief 替换协调键或模板部件名。
    /// @param[in] assignment 名称声明。
    void name(NameAssignment assignment);

    /// @brief 设置元素主命令。
    /// @param[in] command 命令，空命令撤销覆盖。
    void command(Command command);

    /// @brief 按类型合并行为配置，不附加运行中的实例。
    /// @param[in] config 不可变的构造配置。
    void addBehavior(std::shared_ptr<const BehaviorDeclaration> config);

    /// @brief 替换同一事件的处理器，不影响其他事件。
    /// @param[in] key 事件选择器身份。
    /// @param[in] install 挂载或更新时安装处理器。
    void event(TypeId key, std::function<void(Widget&)> install);

    /// @brief 替换对外开放的子元素列表。
    /// @param[in] elements 声明的子元素。
    void children(Elements elements);

    /// @brief 捕获静态值或保留绑定，挂载前不读取数据源。
    /// @tparam T 属性类型。
    /// @tparam V 声明值类型。
    /// @param[in] key 已解析的属性。
    /// @param[in] value 声明值或绑定。
    /// @return 自有值或需要独立生命周期的属性条目。
    /// @throws LogicError 字符串属性接收到空指针。
    template <class T, class V>
        requires (std::same_as<V, Binding<T>> ||
                  (std::convertible_to<V, T> && requires(V v) { T{std::move(v)}; } &&
                   !(std::same_as<T, std::string> && std::same_as<V, std::nullptr_t>)))
    static auto capture(const PropertyDescriptor<T>& key, V&& value) {
        if constexpr (std::same_as<V, Binding<T>>) {
            return PropertyEntry{&key, {}, std::make_shared<const Binding<T>>(std::move(value))};
        } else {
            if constexpr (std::same_as<T, std::string> && std::is_pointer_v<V>) {
                if (!value) {
                    throw LogicError("A string property cannot be constructed from a null pointer");
                }
            }
            if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T> || std::same_as<T, std::string>) {
                return PipeValue<T>{&key, T{std::move(value)}};
            } else {
                return PropertyEntry{&key, std::make_shared<const T>(std::move(value)), {}};
            }
        }
    }

private:
    ElementData& edit();
    void checkType(TypeId expected) const;
    void prepareEntries();
    static void checkDetached(const Widget& widget);
    void collectFull(const Widget& widget);
    static std::shared_ptr<const PropertyDefaults> makeDefaults(Element prototype, TypeId type);
    bool beginSparse(const Control& widget, const PropertyDefaults& defaults);
    void endSparse(const Widget& widget, const PropertyDefaults& defaults);
    std::shared_ptr<ElementData> data_;
    std::vector<PropertyEntry> entries_;
    bool empty_ = false;
};

/// @brief 在左侧控件类型确定后才解析普通属性。
/// @tparam Resolve 属性描述符选择函数。
/// @tparam V 声明值或绑定。
template <class Resolve, class V>
struct PropertyAssignment {
    Resolve resolve; ///< 解析目标控件的属性。
    V value;         ///< 声明值或绑定。
};

/// @brief 无状态的普通属性选择器。
/// @tparam Resolve 依据具体控件类型查找静态成员。
template <auto Resolve>
struct PropertySelector {
    /// @brief 组合选择器和声明值。
    /// @tparam V 声明值类型。
    /// @param[in] value 声明值或绑定。
    /// @return 等待左侧控件的属性声明。
    template <class V>
    constexpr auto operator<<(V value) const {
        return PropertyAssignment{Resolve, std::move(value)};
    }
};

} // namespace detail

/// @brief 检查已冻结元素的实际类型并恢复该类型的属性及事件选择器。
/// @tparam C 精确控件类型，不匹配时管道抛出 LogicError。
template <std::derived_from<Widget> C>
    requires std::same_as<C, std::remove_cv_t<C>>
inline constexpr detail::ElementHost<C> as{};

/// @brief 指定附加属性的值或绑定，描述符须具有静态存储期。
/// @tparam T 附加属性类型。
/// @tparam V 声明值类型。
/// @param[in] key 附加属性描述符。
/// @param[in] value 声明值或绑定。
/// @return 可应用于临时控件的属性声明。
template <class T, class V>
    requires requires(const AttachedProperty<T>& key, V v) {
        detail::PropertyPipe::capture(key, std::move(v));
    }
auto operator<<(const AttachedProperty<T>& key, V value) {
    return detail::PropertyAssignment{
        [&key](auto) -> const AttachedProperty<T>& { return key; }, std::move(value)};
}

/// @brief 禁止引用临时附加属性，声明必须使用长期有效的描述符。
/// @tparam T 属性类型。
/// @tparam V 声明值类型。
/// @param[in] key 临时描述符。
/// @param[in] value 声明值。
template <class T, class V>
void operator<<(const AttachedProperty<T>&& key, V value) = delete;

/// @brief 按值持有的声明。复制后可分别追加属性，转换为 Element 时冻结。
/// @tparam C 用于编译期属性查找的控件类型。
/// @tparam Values 依次追加的声明值。
template <class C, class... Values>
class Declaration {
public:
    /// @brief 从临时控件提取初始状态。
    /// @param[in] widget 分离构建器。
    explicit Declaration(C&& widget) requires (sizeof...(Values) == 0) : pipe_(widget) {}

    /// @brief 从已有元素开始通用派生，不假定具体控件类型。
    /// @param[in] element 原元素。
    explicit Declaration(const Element& element)
        requires (std::same_as<C, Widget> && sizeof...(Values) == 0) : pipe_(element) {}

    /// @brief 保留已追加的通用声明，检查并恢复具体宿主类型。
    /// @tparam Host 精确控件类型。
    /// @param[in] declaration 通用声明。
    /// @param[in] host 目标类型标记。
    /// @return 已验证的类型化声明。
    /// @throws LogicError 元素为空或类型不匹配。
    template <class Host>
    friend auto operator|(Declaration declaration, detail::ElementHost<Host> host)
        requires std::same_as<C, Widget> {
        return declaration.restore(host);
    }

    /// @brief 冻结副本，保留原声明。
    /// @return 不可变元素。
    operator Element() const & { return Declaration(*this).freeze(); }

    /// @brief 消费临时声明，直接转移属性表。
    /// @return 不可变元素。
    operator Element() && { return freeze(); }

    /// @brief 为当前控件类型解析并应用属性。
    /// @tparam Resolve 属性选择函数。
    /// @tparam V 声明值类型。
    /// @param[in] declaration 原声明。
    /// @param[in] assignment 属性声明。
    /// @return 包含新属性的声明。
    template <class Resolve, class V>
        requires requires(Resolve resolve, V v) {
            detail::PropertyPipe::capture(resolve(std::type_identity<C>{}), std::move(v));
        }
    friend auto operator|(Declaration declaration, detail::PropertyAssignment<Resolve, V> assignment) {
        auto value = detail::PropertyPipe::capture(assignment.resolve(std::type_identity<C>{}),
                                                   std::move(assignment.value));
        return declaration.append(std::move(value));
    }

    /// @brief 指定协调键或模板部件名。
    /// @param[in] declaration 原声明。
    /// @param[in] assignment 名称声明。
    /// @return 更新名称的声明。
    friend Declaration operator|(Declaration declaration, detail::NameAssignment assignment) {
        declaration.pipe_.name(std::move(assignment));
        return declaration;
    }

    /// @brief 在最终属性生效后由控件映射主命令。
    /// @param[in] declaration 原声明。
    /// @param[in] assignment 主命令。
    /// @return 更新命令的声明。
    friend Declaration operator|(Declaration declaration, detail::CommandAssignment assignment) {
        declaration.pipe_.command(std::move(assignment.command));
        return declaration;
    }

    /// @brief 在支持附加行为的控件上声明行为。
    /// @param[in] declaration 原声明。
    /// @param[in] assignment 行为配置。
    /// @return 同类型配置被替换、其他行为保持不变的声明。
    friend Declaration operator|(Declaration declaration, detail::BehaviorAssignment assignment)
        requires std::derived_from<C, Control> {
        declaration.pipe_.addBehavior(std::move(assignment.config));
        return declaration;
    }

    /// @brief 仅接受控件已有的事件及其原始回调签名。
    /// @tparam Resolve 事件方法选择函数。
    /// @tparam F 回调类型。
    /// @param[in] declaration 原声明。
    /// @param[in] assignment 事件声明。
    /// @return 更新回调的声明。
    template <auto Resolve, class F>
        requires requires(C& host, F handler) {
            (host.*Resolve(std::type_identity<C>{}))(std::move(handler));
        }
    friend Declaration operator|(Declaration declaration, detail::EventAssignment<Resolve, F> assignment) {
        declaration.pipe_.event(TypeId(&detail::EventSelector<Resolve>::tag),
            installer(Resolve(std::type_identity<C>{}), std::move(assignment.handler)));
        return declaration;
    }

    /// @brief 设置子元素。
    /// @param[in] elements 子元素列表。
    void setChildren(Elements elements) { pipe_.children(std::move(elements)); }

private:
    template <class, class...>
    friend class Declaration;

    Declaration(detail::PropertyPipe&& pipe, std::tuple<Values...>&& values)
        : pipe_(std::move(pipe)), values_(std::move(values)) {}

    template <class Host>
    auto restore(detail::ElementHost<Host>) {
        pipe_.template requireHost<Host>();
        return Declaration<Host, Values...>(std::move(pipe_), std::move(values_));
    }

    // 继承事件属于声明该方法的基类，挂载工厂不一定构造临时构建器的派生类型。
    template <class Host, class Result, class Handler>
    static auto installer(Result (Host::*setter)(Handler), std::type_identity_t<Handler> handler) {
        return [setter, handler = std::move(handler)](Widget& widget) {
            (dynamic_cast<Host&>(widget).*setter)(handler);
        };
    }

    template <class... Previous, class V>
    Declaration(detail::PropertyPipe&& pipe, std::tuple<Previous...>&& previous, V&& value)
        : pipe_(std::move(pipe)),
          values_(std::tuple_cat(std::move(previous), std::tuple<V>(std::move(value)))) {}

    template <class V>
    auto append(V&& value) {
        return Declaration<C, Values..., V>(std::move(pipe_), std::move(values_), std::move(value));
    }

    Element freeze() {
        std::shared_ptr<std::tuple<Values...>> owner;
        if constexpr ((!std::same_as<Values, PropertyEntry> || ...)) {
            owner = std::make_shared<std::tuple<Values...>>(std::move(values_));
        }
        const auto entry = [&]<class V>(V& item) -> PropertyEntry {
            if constexpr (std::same_as<V, PropertyEntry>) {
                return std::move(item);
            } else {
                return {item.key, std::shared_ptr<const void>(owner, &item.value), {}};
            }
        };
        return std::apply([&](auto&... items) {
            std::array<PropertyEntry, sizeof...(Values)> changes{entry(items)...};
            return std::move(pipe_).finish(changes);
        }, owner ? *owner : values_);
    }

    detail::PropertyPipe pipe_;
    std::tuple<Values...> values_;
};

/// @brief 从分离构建器开始属性管道。
/// @tparam C 控件类型。
/// @tparam Assignment 声明类型。
/// @param[in] widget 临时构建器。
/// @param[in] assignment 属性声明。
/// @return 独立于临时控件的声明值。
/// @throws LogicError 控件已关联调度器。
template <std::derived_from<Widget> C, class Assignment>
    requires (!std::is_const_v<C> && requires(Declaration<C> declaration, Assignment assignment) {
        std::move(declaration) | std::move(assignment);
    })
auto operator|(C&& widget, Assignment assignment) {
    return Declaration<C>(std::move(widget)) | std::move(assignment);
}

/// @brief 从已有不可变元素开始管道，只开放通用声明和显式类型检查。
/// @tparam E 元素引用或值类型。
/// @tparam Assignment 声明类型。
/// @param[in] element 原元素。
/// @param[in] assignment 通用声明或宿主类型标记。
/// @return 不修改原元素的派生声明。
/// @throws LogicError 显式恢复的宿主类型与原元素不符。
template <class E, class Assignment>
    requires (std::same_as<std::remove_cvref_t<E>, Element> &&
              requires(Declaration<Widget> declaration, Assignment assignment) {
                  std::move(declaration) | std::move(assignment);
              })
auto operator|(E&& element, Assignment assignment) {
    return Declaration<Widget>(element) | std::move(assignment);
}

/// @brief 结构声明与普通属性短名；与类型名冲突时使用 `properties::` 限定。
namespace properties {

inline constexpr auto Key = detail::ElementName::Key; ///< 同级元素的协调键。
inline constexpr auto Part = detail::ElementName::Part; ///< 控件模板内的部件名。

/// @brief 元素主命令选择器。
struct CommandSelector {
    /// @brief 保存无参动作或已有命令。
    /// @tparam F 可复制的无参动作类型。
    /// @param[in] handler 命令或动作。
    /// @return 主命令声明。
    template <class F>
        requires (std::copy_constructible<F> && std::invocable<F&>)
    auto operator<<(F handler) const {
        return detail::CommandAssignment{Command(std::move(handler))};
    }
};

inline constexpr CommandSelector OnCommand{}; ///< 最终属性决定主命令对应的动作。

/// @brief 将控件已有的事件设置方法暴露为管道选择器。
/// @param Name 事件名，不含 on 前缀。
#define JEWEL_EVENT_SELECTOR(Name)                                                           \
    inline constexpr ::jewel::detail::EventSelector<                                        \
        []<class C>(::std::type_identity<C>) -> decltype(&C::on##Name) {                    \
            return &C::on##Name;                                                           \
        }> On##Name{};

JEWEL_EVENT_SELECTOR(Activate)
JEWEL_EVENT_SELECTOR(BackRequested)
JEWEL_EVENT_SELECTOR(Checked)
JEWEL_EVENT_SELECTOR(Click)
JEWEL_EVENT_SELECTOR(Closed)
JEWEL_EVENT_SELECTOR(Dismiss)
JEWEL_EVENT_SELECTOR(ExpandedChanged)
JEWEL_EVENT_SELECTOR(ItemInvoked)
JEWEL_EVENT_SELECTOR(Navigated)
JEWEL_EVENT_SELECTOR(Navigating)
JEWEL_EVENT_SELECTOR(PaneOpenChanged)
JEWEL_EVENT_SELECTOR(SearchSubmitted)
JEWEL_EVENT_SELECTOR(SearchTextChanged)
JEWEL_EVENT_SELECTOR(SelectionChanged)
JEWEL_EVENT_SELECTOR(Submit)
JEWEL_EVENT_SELECTOR(TextChanged)
JEWEL_EVENT_SELECTOR(Toggled)
JEWEL_EVENT_SELECTOR(ValueChanged)

/// @brief 子元素声明，保留原有子树所有权和协调语义。
struct ChildrenSelector {
    /// @brief 已收集的子元素声明。
    struct Assignment {
        Elements elements; ///< 按声明顺序排列的子元素。
    };

    /// @brief 收集子元素。
    /// @param[in] elements 子元素列表。
    /// @return 等待左侧构建器的子元素声明。
    Assignment operator<<(Elements elements) const {
        return {std::move(elements)};
    }
};

inline constexpr ChildrenSelector Children{}; ///< 子元素列表选择器。

/// @brief 设置声明的子元素列表。
/// @tparam C 控件类型。
/// @tparam Values 已配置的属性值类型。
/// @param[in] declaration 原声明。
/// @param[in] assignment 子元素声明。
/// @return 包含子元素的声明。
template <class C, class... Values>
auto operator|(Declaration<C, Values...> declaration, ChildrenSelector::Assignment assignment) {
    declaration.setChildren(std::move(assignment.elements));
    return declaration;
}

/// @brief 在当前命名空间声明属性短名，由左侧控件类型查找对应的静态描述符。
/// @param Name 不带 Property 后缀的属性名。
#define JEWEL_PROPERTY_SELECTOR(Name)                                                          \
    inline constexpr ::jewel::detail::PropertySelector<                                        \
        []<class C>(::std::type_identity<C>) -> decltype((C::Name##Property)) {                 \
            return C::Name##Property;                                                          \
        }>                                                                                     \
        Name{};

JEWEL_PROPERTY_SELECTOR(AcceptsReturn)
JEWEL_PROPERTY_SELECTOR(Action)
JEWEL_PROPERTY_SELECTOR(Actions)
JEWEL_PROPERTY_SELECTOR(Activated)
inline constexpr auto& OnActivated = Activated; ///< 列表行激活复用已有的处理器属性。
JEWEL_PROPERTY_SELECTOR(Alignment)
JEWEL_PROPERTY_SELECTOR(Axis)
JEWEL_PROPERTY_SELECTOR(BackButtonEnabled)
JEWEL_PROPERTY_SELECTOR(BackButtonVisible)
JEWEL_PROPERTY_SELECTOR(Background)
JEWEL_PROPERTY_SELECTOR(Badge)
JEWEL_PROPERTY_SELECTOR(Blur)
JEWEL_PROPERTY_SELECTOR(BorderBrush)
JEWEL_PROPERTY_SELECTOR(BorderDash)
JEWEL_PROPERTY_SELECTOR(BorderLineCap)
JEWEL_PROPERTY_SELECTOR(BorderLineJoin)
JEWEL_PROPERTY_SELECTOR(BorderMiterLimit)
JEWEL_PROPERTY_SELECTOR(BorderOffset)
JEWEL_PROPERTY_SELECTOR(BorderScaling)

/// @brief 统一宽度简写与逐边宽度共用同一个属性。
struct BorderThicknessSelector {
    /// @brief 传递逐边宽度、空值或绑定，单个浮点宽度展开为四边同宽。
    /// @tparam V 声明值类型。
    /// @param[in] value 宽度或绑定。
    /// @return 逐边宽度声明。
    template <class V>
    auto operator<<(V value) const {
        constexpr detail::PropertySelector<
            []<class C>(std::type_identity<C>) -> decltype((C::BorderThicknessProperty)) {
                return C::BorderThicknessProperty;
            }> selector;
        if constexpr (std::same_as<V, float>) {
            return selector << Thickness::all(value < 0.0f ? 0.0f : value);
        } else {
            return selector << std::move(value);
        }
    }
};

inline constexpr BorderThicknessSelector BorderThickness{}; ///< 逐边宽度或统一宽度。
JEWEL_PROPERTY_SELECTOR(CheckState)
JEWEL_PROPERTY_SELECTOR(Checked)
JEWEL_PROPERTY_SELECTOR(ClientSize)
JEWEL_PROPERTY_SELECTOR(Clip)
JEWEL_PROPERTY_SELECTOR(ClipToBounds)
JEWEL_PROPERTY_SELECTOR(CloseIcon)
JEWEL_PROPERTY_SELECTOR(ColumnSpacing)
JEWEL_PROPERTY_SELECTOR(Columns)
JEWEL_PROPERTY_SELECTOR(Compact)
JEWEL_PROPERTY_SELECTOR(CompactPaneLength)
JEWEL_PROPERTY_SELECTOR(Content)
JEWEL_PROPERTY_SELECTOR(ContentView)
JEWEL_PROPERTY_SELECTOR(ContextMenu)
JEWEL_PROPERTY_SELECTOR(CornerRadii)
JEWEL_PROPERTY_SELECTOR(CornerSmoothing)
JEWEL_PROPERTY_SELECTOR(Cursor)
JEWEL_PROPERTY_SELECTOR(CustomBody)
JEWEL_PROPERTY_SELECTOR(Decorations)
JEWEL_PROPERTY_SELECTOR(Document)
JEWEL_PROPERTY_SELECTOR(Duration)
JEWEL_PROPERTY_SELECTOR(Elevation)
JEWEL_PROPERTY_SELECTOR(Enabled)
JEWEL_PROPERTY_SELECTOR(EstimatedItemExtent)
JEWEL_PROPERTY_SELECTOR(ExpandDirection)
JEWEL_PROPERTY_SELECTOR(Expanded)
JEWEL_PROPERTY_SELECTOR(Flyout)
JEWEL_PROPERTY_SELECTOR(FlyoutPlacement)
JEWEL_PROPERTY_SELECTOR(FocusOnPress)
JEWEL_PROPERTY_SELECTOR(Focusable)
JEWEL_PROPERTY_SELECTOR(Font)
JEWEL_PROPERTY_SELECTOR(FontFamily)
JEWEL_PROPERTY_SELECTOR(FontSize)
JEWEL_PROPERTY_SELECTOR(FontStyle)
JEWEL_PROPERTY_SELECTOR(FontWeight)
JEWEL_PROPERTY_SELECTOR(FooterItems)
JEWEL_PROPERTY_SELECTOR(Foreground)
JEWEL_PROPERTY_SELECTOR(Generation)
JEWEL_PROPERTY_SELECTOR(GroupName)
JEWEL_PROPERTY_SELECTOR(Header)
JEWEL_PROPERTY_SELECTOR(High)
JEWEL_PROPERTY_SELECTOR(HitTestShape)
JEWEL_PROPERTY_SELECTOR(HitTestVisible)
JEWEL_PROPERTY_SELECTOR(HorizontalAlignment)
JEWEL_PROPERTY_SELECTOR(HorizontalScrollBarVisibility)
JEWEL_PROPERTY_SELECTOR(Icon)
JEWEL_PROPERTY_SELECTOR(Inset)
JEWEL_PROPERTY_SELECTOR(Interactive)
JEWEL_PROPERTY_SELECTOR(IsChecked)
JEWEL_PROPERTY_SELECTOR(IsExpanded)
JEWEL_PROPERTY_SELECTOR(IsIndeterminate)
JEWEL_PROPERTY_SELECTOR(IsPaneOpen)
JEWEL_PROPERTY_SELECTOR(IsSelectedIndex)
JEWEL_PROPERTY_SELECTOR(IsThreeState)
JEWEL_PROPERTY_SELECTOR(ItemExtent)
JEWEL_PROPERTY_SELECTOR(Items)
JEWEL_PROPERTY_SELECTOR(ItemsLayout)
JEWEL_PROPERTY_SELECTOR(Kind)
JEWEL_PROPERTY_SELECTOR(Label)
JEWEL_PROPERTY_SELECTOR(LargeStep)
JEWEL_PROPERTY_SELECTOR(LetterSpacing)
JEWEL_PROPERTY_SELECTOR(LightDismissEnabled)
JEWEL_PROPERTY_SELECTOR(LineHeight)
JEWEL_PROPERTY_SELECTOR(LineSpacing)
JEWEL_PROPERTY_SELECTOR(Low)
JEWEL_PROPERTY_SELECTOR(Margin)
JEWEL_PROPERTY_SELECTOR(Mark)
JEWEL_PROPERTY_SELECTOR(MaxHeight)
JEWEL_PROPERTY_SELECTOR(MaxLines)
JEWEL_PROPERTY_SELECTOR(MaxWidth)
JEWEL_PROPERTY_SELECTOR(Maximum)
JEWEL_PROPERTY_SELECTOR(Message)
JEWEL_PROPERTY_SELECTOR(MinHeight)
JEWEL_PROPERTY_SELECTOR(MinWidth)
JEWEL_PROPERTY_SELECTOR(Minimum)
JEWEL_PROPERTY_SELECTOR(Mode)
JEWEL_PROPERTY_SELECTOR(Name)
JEWEL_PROPERTY_SELECTOR(Opacity)
JEWEL_PROPERTY_SELECTOR(OpenPaneLength)
JEWEL_PROPERTY_SELECTOR(Orientation)
JEWEL_PROPERTY_SELECTOR(Overscan)
JEWEL_PROPERTY_SELECTOR(Padding)
JEWEL_PROPERTY_SELECTOR(Page)
JEWEL_PROPERTY_SELECTOR(Palette)
JEWEL_PROPERTY_SELECTOR(Pane)
JEWEL_PROPERTY_SELECTOR(PaneDisplayMode)
JEWEL_PROPERTY_SELECTOR(PaneFooter)
JEWEL_PROPERTY_SELECTOR(PaneHeader)
JEWEL_PROPERTY_SELECTOR(PanePlacement)
JEWEL_PROPERTY_SELECTOR(PaneToggleVisible)
JEWEL_PROPERTY_SELECTOR(Placeholder)
JEWEL_PROPERTY_SELECTOR(Roots)
JEWEL_PROPERTY_SELECTOR(RowSpacing)
JEWEL_PROPERTY_SELECTOR(Rows)
JEWEL_PROPERTY_SELECTOR(ScrollBarBrush)
JEWEL_PROPERTY_SELECTOR(ScrollBarThickness)
JEWEL_PROPERTY_SELECTOR(SearchPlaceholder)
JEWEL_PROPERTY_SELECTOR(SearchText)
JEWEL_PROPERTY_SELECTOR(SearchVisible)
JEWEL_PROPERTY_SELECTOR(Selected)
JEWEL_PROPERTY_SELECTOR(SelectedIndex)
JEWEL_PROPERTY_SELECTOR(SelectedIndices)
JEWEL_PROPERTY_SELECTOR(SelectedItem)
JEWEL_PROPERTY_SELECTOR(SelectedItems)
JEWEL_PROPERTY_SELECTOR(SelectionMode)
JEWEL_PROPERTY_SELECTOR(SettingsItem)
JEWEL_PROPERTY_SELECTOR(SettingsVisible)
JEWEL_PROPERTY_SELECTOR(Shadow)
JEWEL_PROPERTY_SELECTOR(Shape)
JEWEL_PROPERTY_SELECTOR(Shortcut)
JEWEL_PROPERTY_SELECTOR(ShowClose)
JEWEL_PROPERTY_SELECTOR(ShowDivider)
JEWEL_PROPERTY_SELECTOR(ShowMaximize)
JEWEL_PROPERTY_SELECTOR(ShowMinimize)
JEWEL_PROPERTY_SELECTOR(Size)
JEWEL_PROPERTY_SELECTOR(SmoothScrolling)
JEWEL_PROPERTY_SELECTOR(Source)
JEWEL_PROPERTY_SELECTOR(Spacing)
JEWEL_PROPERTY_SELECTOR(Step)
JEWEL_PROPERTY_SELECTOR(Stretch)
JEWEL_PROPERTY_SELECTOR(Submenu)
JEWEL_PROPERTY_SELECTOR(SupportingText)
JEWEL_PROPERTY_SELECTOR(TabIndex)
JEWEL_PROPERTY_SELECTOR(TemplateKey)
JEWEL_PROPERTY_SELECTOR(Text)
JEWEL_PROPERTY_SELECTOR(Thickness)
JEWEL_PROPERTY_SELECTOR(ThousandsSeparator)
JEWEL_PROPERTY_SELECTOR(Tint)
JEWEL_PROPERTY_SELECTOR(Title)
JEWEL_PROPERTY_SELECTOR(Toggleable)
JEWEL_PROPERTY_SELECTOR(Tooltip)
JEWEL_PROPERTY_SELECTOR(TrailingIcon)
JEWEL_PROPERTY_SELECTOR(TrailingText)
JEWEL_PROPERTY_SELECTOR(Transform)
JEWEL_PROPERTY_SELECTOR(TransformOrigin)
JEWEL_PROPERTY_SELECTOR(Trimming)
JEWEL_PROPERTY_SELECTOR(TypeScale)
JEWEL_PROPERTY_SELECTOR(Value)
JEWEL_PROPERTY_SELECTOR(Variant)
JEWEL_PROPERTY_SELECTOR(Vertical)
JEWEL_PROPERTY_SELECTOR(VerticalScrollable)
JEWEL_PROPERTY_SELECTOR(HorizontalScrollable)
JEWEL_PROPERTY_SELECTOR(ViewportSize)
JEWEL_PROPERTY_SELECTOR(VerticalAlignment)
JEWEL_PROPERTY_SELECTOR(VerticalScrollBarVisibility)
JEWEL_PROPERTY_SELECTOR(Visibility)
JEWEL_PROPERTY_SELECTOR(Wrapping)
JEWEL_PROPERTY_SELECTOR(ZIndex)

} // namespace properties
} // namespace jewel
