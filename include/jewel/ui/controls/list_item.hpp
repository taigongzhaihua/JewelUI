#pragma once

/// @file
/// @brief 列表项控件 `ListItem`：一行可点的容器，前置内容加标题、辅助文本与尾部文本。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jewel {

/// @brief 列表项（设计 05 §7.1.9）。
///
/// 列表项是列表里的一行容器：它继承 `ContentControl`，自己管理悬停、按下、点击、空格与
/// 回车、焦点停靠、命令与选中态（与 `RadioButton` 同一路子，而不是继承按钮）。外观由
/// 当前设计语言包的 `ListItemVisual` 决定，控件只报告状态。
///
/// 一行里各部分的归属是刻意的：
///
/// - **标题、辅助文本、尾部文本由外观实现排版**：MD3 的行高、字号、字距与基线都成组
///   绑定，拆给三个 `TextBlock` 反而要页面自己拼行高。
/// - **前置内容（图标、头像）是挂载的子控件**：`content()` 就是前置槽，页面放
///   `VectorImage` 或 `Image` 进去，控件负责把它摆到实现给出的盒子里，并把
///   `currentColor` 改成当前状态的前置色。直接持有 `Ref<ListItem>`（不经过元素树
///   挂载）时用 `content(Ref<Widget>)` 附加已构建的前置控件。
/// - **整行自定义正文**：`body(Element)` 把任意子元素铺满整行，外观只画容器、状态反馈与
///   分隔线。`List` 的元素模板工厂返回的非 `ListItem` 元素就是作为某一行的 `body()` 实例化的。
///
/// @code{.cpp}
/// ListItem("Wi-Fi").supportingText("已连接").selected(true);
/// ListItem("相册").content(Element(VectorImage(icon)));
/// ListItem().body(Element(myCustomRow));
/// @endcode
///
/// @par 选中态
/// 选中只是**声明**：点击不会自动选中。列表是单选还是多选属于页面的事，控件只负责
/// 把 `selected()` 画出来（MD3 换 `secondary-container` 容器与 `on-secondary-container`
/// 文本色）。
/// @par 生命周期
/// 由 `Ref<T>` 持有；点击回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API ListItem : public ContentControl {
public:
    /// @brief 主状态组：同一时刻只有一个是当前状态。
    enum class CommonState : std::uint8_t {
        Normal,      ///< 指针不在列表项上，也没有按下。
        PointerOver, ///< 指针悬停在列表项上。
        Pressed,     ///< 指针主键在列表项上按下且尚未释放。
    };

    /// @brief 焦点状态组：与主状态组并行。
    enum class FocusState : std::uint8_t {
        Unfocused, ///< 没有键盘焦点。
        Focused,   ///< 持有键盘焦点。
    };

    /// @brief 选中状态组：与其它两组并行。
    ///
    /// `List` 通过写入 `SelectedProperty` 驱动这一组状态；外观实现可以在 `stateChanged()` 里
    /// 为选中/取消选中起过渡，MD3 直接把容器换成 `secondary-container`、文本换成
    /// `on-secondary-container`。
    enum class SelectionState : std::uint8_t {
        Unselected, ///< 未选中。
        Selected,   ///< 选中：列表选中了这一行。
    };

    /// @brief 点击回调类型。
    using ClickHandler = std::function<void(const RoutedEventArgs&)>;

    /// @brief 构造空的单行列表项。
    ListItem() noexcept = default;

    /// @brief 以标题构造单行列表项。
    /// @param text 标题文本，按 UTF-8 保存。
    explicit ListItem(std::string text);

    /// @brief 以整行自定义内容构造列表项。
    /// @param body 任意子元素；铺满整行，见 `body()`。
    explicit ListItem(Element body);

    /// @brief 在指定调度器上构造空的单行列表项。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit ListItem(Dispatcher& dispatcher);

    /// @brief 该类型的运行时标识。
    /// @return `ListItem` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<ListItem>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ListItem)

    /// @brief 设置标题文本。
    /// @param value 标题文本，按 UTF-8 保存；空字符串表示没有标题。
    /// @return 自身引用，便于链式调用。
    ListItem& text(std::string value);

    /// @brief 当前标题文本。
    /// @return 标题文本的引用；未设置时为空。
    const std::string& text() const noexcept { return text_; }

    /// @brief 设置点击回调。
    ///
    /// 指针点击、空格/回车与 `performClick()` 最终都走到这里；`List` 的激活命令也是通过
    /// 同一个点击入口生效。
    /// @param handler 点击时调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    ListItem& onClick(ClickHandler handler);

    /// @brief 触发一次点击，效果与完成一次按压相同。
    ///
    /// 指针与键盘输入最终都汇聚到这里，处理器因此只有一条调用路径。
    virtual void performClick();

    /// @brief 当前主状态。
    /// @return 组内当前状态；用于模板分支与诊断。
    CommonState commonState() const { return commonState_; }

    /// @brief 当前焦点状态。
    /// @return 组内当前状态；与主状态并行成立。
    FocusState focusState() const { return focusState_; }

    /// @brief 当前选中状态组的取值。
    /// @return 与 `isSelected()` 同值，供状态组诊断与模板分支使用。
    SelectionState selectionState() const {
        return selected_ ? SelectionState::Selected : SelectionState::Unselected;
    }

    /// @brief 设置外观样式名。
    ///
    /// 空字符串为普通列表项；MD3 另认识 `"navigation"`（导航项）与 `"navigation-compact"`
    /// （导航窄栏里的图标项）：前者在行内画圆角选中指示器，后者只居中画前置图标。
    /// @param value 样式名。
    /// @return 自身引用，便于链式调用。
    ListItem& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；默认空。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 设置辅助文本。
    ///
    /// 有辅助文本就是两行项（MD3 的最小高度随之从 56 DIP 变成 72 DIP），空字符串回到
    /// 单行项。
    /// @param value 辅助文本；空表示没有。
    /// @return 自身引用，便于链式调用。
    ListItem& supportingText(std::string value);

    /// @brief 当前辅助文本。
    /// @return 辅助文本的引用；未设置时为空。
    const std::string& supportingText() const noexcept { return supporting_; }

    /// @brief 设置尾部文本。
    ///
    /// 尾部文本是"元数据"（`24 min`、`100+`），跟着行中线右对齐；要放控件（开关、
    /// 复选）的那一格留给后面的版本。
    /// @param value 尾部文本；空表示没有。
    /// @return 自身引用，便于链式调用。
    ListItem& trailingText(std::string value);

    /// @brief 当前尾部文本。
    /// @return 尾部文本的引用；未设置时为空。
    const std::string& trailingText() const noexcept { return trailing_; }

    /// @brief 设置选中态。
    ///
    /// 写入会切换 `SelectionState` 状态组并通知外观实现；`List` 在装饰行时通过
    /// `SelectedProperty` 驱动同一个入口，因此程序化写入与列表选中走同一条路。
    /// @param value 选中时换容器与文本令牌。
    /// @return 自身引用，便于链式调用。
    ListItem& selected(bool value);

    /// @brief 当前是否选中。
    /// @return 选中时为 `true`。
    bool isSelected() const noexcept { return selected_; }

    /// @brief 设置是否在行底部画一条分隔线。
    ///
    /// 线画在行**内部**（不占额外高度），因此列表用哪种项布局都不必为它留空隙：
    /// 堆叠、折行、虚拟化都能用同一条线。`List` 会给除最后一行之外的行打开它。
    /// @param value 画线时为 `true`。
    /// @return 自身引用，便于链式调用。
    ListItem& showDivider(bool value);

    /// @brief 当前是否画行底分隔线。
    /// @return 画线时为 `true`。
    bool showsDivider() const noexcept { return showDivider_; }

    /// @brief 设置整行自定义内容。
    ///
    /// 列表项默认负责排版前置槽、标题、辅助文本与尾部文本；调用 `body()` 后改为把任意
    /// 子元素铺满整行，外观实现只画行容器、选中底色、悬停/按下/焦点反馈与分隔线。
    /// 列表项本身仍是可交互控件：点击、空格/回车、命令、焦点与选中态照常工作；自定义内容
    /// 不参与命中与焦点（整行的交互归列表项）。行高至少 56 DIP，内容更高时随内容撑高。
    /// @param value 任意子元素；空元素回到没有正文的空白行。
    /// @return 自身引用，便于链式调用。
    ListItem& body(Element value);

    /// @brief 是否处于整行自定义内容模式。
    /// @return 调过 `body()` 或打开过 `CustomBodyProperty` 时为 `true`。
    bool hasCustomBody() const noexcept { return customBody_; }

private:
    // 属性键要求读取函数按值返回，因此每个属性都有一个按值返回的姊妹函数。
    std::string textValue() const { return text_; }
    std::string variantValue() const { return variant_; }
    std::string supportingValue() const { return supporting_; }
    std::string trailingValue() const { return trailing_; }
    bool showDividerValue() const noexcept { return showDivider_; }
    bool customBodyValue() const noexcept { return customBody_; }
    void writeText(std::string value);
    void writeVariant(std::string value);
    void writeSupportingText(std::string value);
    void writeTrailingText(std::string value);
    void writeSelected(bool value);
    void writeShowDivider(bool value);
    void writeCustomBody(bool value);

public:
    /// @brief 属性标识：标题文本。
    static inline const PropertyDescriptor<std::string> TextProperty =
        detail::makeProperty<std::string, ListItem, &ListItem::writeText, &ListItem::textValue>(
            "ListItem.Text", Invalidation::Measure);

    /// @brief 属性标识：外观样式名。
    static inline const PropertyDescriptor<std::string> VariantProperty =
        detail::makeProperty<std::string, ListItem, &ListItem::writeVariant,
                             &ListItem::variantValue>(
            "ListItem.Variant", Invalidation::Measure);

    /// @brief 属性标识：辅助文本。
    static inline const PropertyDescriptor<std::string> SupportingTextProperty =
        detail::makeProperty<std::string, ListItem, &ListItem::writeSupportingText,
                             &ListItem::supportingValue>(
            "ListItem.SupportingText", Invalidation::Measure);

    /// @brief 属性标识：尾部文本。
    static inline const PropertyDescriptor<std::string> TrailingTextProperty =
        detail::makeProperty<std::string, ListItem, &ListItem::writeTrailingText,
                             &ListItem::trailingValue>(
            "ListItem.TrailingText", Invalidation::Measure);

    /// @brief 属性标识：选中态。
    static inline const PropertyDescriptor<bool> SelectedProperty =
        detail::makeProperty<bool, ListItem, &ListItem::writeSelected, &ListItem::isSelected>(
            "ListItem.Selected", Invalidation::Paint);

    /// @brief 属性标识：行底分隔线。
    static inline const PropertyDescriptor<bool> ShowDividerProperty =
        detail::makeProperty<bool, ListItem, &ListItem::writeShowDivider,
                             &ListItem::showDividerValue>("ListItem.ShowDivider",
                                                          Invalidation::Paint);

    /// @brief 属性标识：是否使用整行自定义内容。
    ///
    /// 一般通过 `body()` 打开；单独声明时与 `Element` 的子节点配合，把唯一子元素当作
    /// 整行正文。
    static inline const PropertyDescriptor<bool> CustomBodyProperty =
        detail::makeProperty<bool, ListItem, &ListItem::writeCustomBody,
                             &ListItem::customBodyValue>("ListItem.CustomBody",
                                                        Invalidation::Measure);

protected:
    /// @brief 把直接附加的前置控件挂成子节点。
    void onContentChanged() override;

    /// @brief 按外观实现给出的行高测量这一行。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把前置内容摆进实现给出的盒子。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 先给前置内容上色，再交给外观实现绘制这一行。
    /// @param[in,out] context 绘制上下文。
    void paint(PaintContext& context) override;

    /// @brief 命中区域：由外观实现给出的容器轮廓。
    /// @return 外观实现给的容器形状。
    Shape surfaceGeometry() const override { return visual_->surface(view()); }

    /// @brief 指针：悬停/按下状态与点击结算。
    /// @param[in,out] args 指针事件参数。
    void onPointerEvent(PointerEventArgs& args) override;

    /// @brief 键盘：空格与回车触发一次点击。
    /// @param[in,out] args 键盘事件参数。
    void onKeyEvent(KeyEventArgs& args) override;

    /// @brief 焦点状态转发给外观实现。
    /// @param[in,out] args 焦点事件参数。
    void onFocusChanged(FocusEventArgs& args) override;

    /// @brief 交给外观实现测量；派生控件可换成自己的外观契约。
    virtual Size measureVisual(Size availableSize, std::optional<Size> content);
    /// @brief 通知外观实现状态变化。
    virtual void stateChangedVisual();
    /// @brief 交给外观实现绘制这一行。
    virtual void paintVisual(PaintContext& context);
    /// @brief 把按压点交给外观实现。
    virtual void pressedVisual(Point position);
    /// @brief 通知外观实现指针抬起。
    virtual void releasedVisual();
    /// @brief 外观实现给出的前置内容盒。
    virtual Rect leadingBoundsVisual() const;
    /// @brief 外观实现给出的前置内容颜色。
    virtual Color contentColorVisual() const;

    /// @brief 把声明的命令接到点击上。
    /// @param[in] command 命令。
    void applyCommand(const Command& command) override;

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

    /// @brief 让点击回调随元素快照往返。
    /// @return 声明式载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 接收元素快照里的点击回调。
    /// @param[in] payload 声明式载荷。
    void applyElement(const detail::ElementPayload& payload) override;

private:
    void setCommonState(CommonState value);
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::ListItemView view() const;
    // 前置内容是子控件、由它自己绘制，实现给的画刷到不了它手里：把颜色写进它的
    // `currentColor` 是最短的通道。
    void applyLeadingColor();

    std::string text_;
    std::string variant_;
    ClickHandler click_;
    std::string supporting_;
    std::string trailing_;
    bool selected_ = false;
    bool showDivider_ = false;
    bool customBody_ = false;
    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    detail::VisualSlot<style::createListItemVisual> visual_{visualHost()};
    // 状态组：悬停/按下与焦点各一组，状态一变就交给外观实现去起过渡。
    CommonState commonState_ = CommonState::Normal;
    FocusState focusState_ = FocusState::Unfocused;
};

} // namespace jewel
