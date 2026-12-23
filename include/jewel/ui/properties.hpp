#pragma once

/// @file
/// @brief 声明式属性管道：`Element e = Button() | properties::Text << "Save";`。

#include <jewel/ui/widget.hpp>

#include <concepts>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace jewel {

/// @brief `Children` 接受的有序子元素列表。
using Elements = std::vector<Element>;

namespace detail {

/// @brief 只写入临时构建器；绑定到挂载时才读取和订阅。
struct PropertyPipe {
    /// @brief 检查管道目标尚未关联调度器。
    /// @param[in] widget 目标构建器。
    /// @throws LogicError 目标不是分离构建器。
    static void check(const Widget& widget) {
        if (widget.isAttached()) {
            throw LogicError("A property pipe requires a detached widget builder");
        }
    }

    /// @brief 写入静态值或保留绑定声明。
    /// @tparam T 属性类型。
    /// @tparam V 声明值类型。
    /// @param[in,out] widget 目标构建器。
    /// @param[in] key 已解析的属性。
    /// @param[in] value 声明值或绑定。
    template <class T, class V>
        requires (std::same_as<V, Binding<T>> ||
                  (std::convertible_to<V, T> && requires(V v) { T{std::move(v)}; }))
    static void apply(Widget& widget, const PropertyDescriptor<T>& key, V&& value) {
        if constexpr (std::same_as<V, Binding<T>>) {
            widget.storeSupplement({&key, {}, std::make_shared<const Binding<T>>(std::move(value))});
        } else {
            widget.setProperty(key, T{std::move(value)});
            if (!widget.attached_.empty()) {
                std::erase_if(widget.attached_, [&](const PropertyEntry& entry) {
                    return entry.key == &key && entry.isBinding();
                });
            }
        }
    }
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

/// @brief 指定附加属性的值或绑定，描述符须具有静态存储期。
/// @tparam T 附加属性类型。
/// @tparam V 声明值类型。
/// @param[in] key 附加属性描述符。
/// @param[in] value 声明值或绑定。
/// @return 可应用于临时控件的属性声明。
template <class T, class V>
    requires requires(Widget& widget, const AttachedProperty<T>& key, V v) {
        detail::PropertyPipe::apply(widget, key, std::move(v));
    }
auto operator<<(const AttachedProperty<T>& key, V value) {
    return detail::PropertyAssignment{
        [&key](const Widget&) -> const AttachedProperty<T>& { return key; }, std::move(value)};
}

/// @brief 配置临时控件并保留具体类型，整条管道在转换为 Element 时生成一次快照。
/// @tparam C 控件类型。
/// @tparam Resolve 属性选择函数。
/// @tparam V 声明值类型。
/// @param[in,out] widget 临时构建器。
/// @param[in] assignment 属性声明。
/// @return 同一临时控件，不可跨完整表达式保存引用。
/// @throws LogicError 控件已关联调度器。
template <std::derived_from<Widget> C, class Resolve, class V>
    requires (!std::is_const_v<C> && requires(C& c, Resolve resolve, V v) {
        detail::PropertyPipe::apply(c, resolve(c), std::move(v));
    })
C&& operator|(C&& widget, detail::PropertyAssignment<Resolve, V> assignment) {
    detail::PropertyPipe::check(widget);
    detail::PropertyPipe::apply(widget, assignment.resolve(widget), std::move(assignment.value));
    return std::move(widget);
}

/// @brief 普通属性短名；与类型名冲突时使用 `properties::` 限定。
namespace properties {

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

/// @brief 设置临时控件的子元素列表。
/// @tparam C 控件类型。
/// @param[in,out] widget 临时构建器。
/// @param[in] assignment 子元素声明。
/// @return 同一临时控件，仅在当前完整表达式内有效。
/// @throws LogicError 控件已关联调度器。
template <std::derived_from<Widget> C>
    requires (!std::is_const_v<C>)
C&& operator|(C&& widget, ChildrenSelector::Assignment assignment) {
    detail::PropertyPipe::check(widget);
    static_cast<Widget&>(widget).children(std::move(assignment.elements));
    return std::move(widget);
}

/// @brief 为各控件共享的属性名称生成选择器，不提前指定宿主类型。
/// @param Name 不带 Property 后缀的属性名。
#define JEWEL_PROPERTY_SELECTOR(Name)                                                          \
    inline constexpr detail::PropertySelector<                                                 \
        []<class C>(const C&) -> decltype((C::Name##Property)) { return C::Name##Property; }>   \
        Name{};

JEWEL_PROPERTY_SELECTOR(AcceptsReturn)
JEWEL_PROPERTY_SELECTOR(Action)
JEWEL_PROPERTY_SELECTOR(Actions)
JEWEL_PROPERTY_SELECTOR(Activated)
JEWEL_PROPERTY_SELECTOR(Alignment)
JEWEL_PROPERTY_SELECTOR(Axis)
JEWEL_PROPERTY_SELECTOR(BackButtonEnabled)
JEWEL_PROPERTY_SELECTOR(BackButtonVisible)
JEWEL_PROPERTY_SELECTOR(Background)
JEWEL_PROPERTY_SELECTOR(Badge)
JEWEL_PROPERTY_SELECTOR(Blur)
JEWEL_PROPERTY_SELECTOR(Border)
JEWEL_PROPERTY_SELECTOR(BorderBrush)
JEWEL_PROPERTY_SELECTOR(BorderThickness)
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
JEWEL_PROPERTY_SELECTOR(VerticalAlignment)
JEWEL_PROPERTY_SELECTOR(VerticalScrollBarVisibility)
JEWEL_PROPERTY_SELECTOR(Visibility)
JEWEL_PROPERTY_SELECTOR(Wrapping)
JEWEL_PROPERTY_SELECTOR(ZIndex)

#undef JEWEL_PROPERTY_SELECTOR

} // namespace properties
} // namespace jewel
