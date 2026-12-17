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
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/controls/button.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jewel {

/// @brief 列表项（设计 05 §7.1.9）。
///
/// 列表项就是"一行按钮"：它继承 `Button`，因此悬停、按下、点击、空格与回车、焦点停靠、
/// 命令、水波纹、焦点环全部与按钮共用同一份语义，控件只多三件事——两段文本与一个选中态。
///
/// 一行里各部分的归属是刻意的：
///
/// - **标题、辅助文本、尾部文本由外观实现排版**：MD3 的行高、字号、字距与基线都成组
///   绑定，拆给三个 `TextBlock` 反而要页面自己拼行高。
/// - **前置内容（图标、头像）是挂载的子控件**：`content()` 就是前置槽，页面放
///   `VectorImage` 或 `Image` 进去，控件负责把它摆到实现给出的盒子里，并把
///   `currentColor` 改成当前状态的前置色。
///
/// @code{.cpp}
/// ListItem("Wi-Fi").supportingText("已连接").selected(true);
/// ListItem("相册").content(Element(VectorImage(icon)));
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
class JEWEL_API ListItem : public Button {
public:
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
    /// 列表项本身仍是一个按钮：点击、空格/回车、命令、焦点与选中态照常工作；自定义内容
    /// 不参与命中与焦点（整行的交互归列表项）。行高至少 56 DIP，内容更高时随内容撑高。
    /// @param value 任意子元素；空元素回到没有正文的空白行。
    /// @return 自身引用，便于链式调用。
    ListItem& body(Element value);

    /// @brief 是否处于整行自定义内容模式。
    /// @return 调过 `body()` 或打开过 `CustomBodyKey` 时为 `true`。
    bool hasCustomBody() const noexcept { return customBody_; }

private:
    // 属性键要求读取函数按值返回，因此每个属性都有一个按值返回的姊妹函数。
    std::string supportingValue() const { return supporting_; }
    std::string trailingValue() const { return trailing_; }
    bool showDividerValue() const noexcept { return showDivider_; }
    bool customBodyValue() const noexcept { return customBody_; }
    void writeSupportingText(std::string value);
    void writeTrailingText(std::string value);
    void writeSelected(bool value);
    void writeShowDivider(bool value);
    void writeCustomBody(bool value);

public:
    /// @brief 属性标识：辅助文本。
    static inline const PropertyKey<std::string> SupportingTextKey =
        detail::makeProperty<std::string, ListItem, &ListItem::writeSupportingText,
                             &ListItem::supportingValue>(
            "ListItem.SupportingText", Invalidation::Measure);

    /// @brief 属性标识：尾部文本。
    static inline const PropertyKey<std::string> TrailingTextKey =
        detail::makeProperty<std::string, ListItem, &ListItem::writeTrailingText,
                             &ListItem::trailingValue>(
            "ListItem.TrailingText", Invalidation::Measure);

    /// @brief 属性标识：选中态。
    static inline const PropertyKey<bool> SelectedKey =
        detail::makeProperty<bool, ListItem, &ListItem::writeSelected, &ListItem::isSelected>(
            "ListItem.Selected", Invalidation::Paint);

    /// @brief 属性标识：行底分隔线。
    static inline const PropertyKey<bool> ShowDividerKey =
        detail::makeProperty<bool, ListItem, &ListItem::writeShowDivider,
                             &ListItem::showDividerValue>("ListItem.ShowDivider",
                                                          Invalidation::Paint);

    /// @brief 属性标识：是否使用整行自定义内容。
    ///
    /// 一般通过 `body()` 打开；单独声明时与 `Element` 的子节点配合，把唯一子元素当作
    /// 整行正文。
    static inline const PropertyKey<bool> CustomBodyKey =
        detail::makeProperty<bool, ListItem, &ListItem::writeCustomBody,
                             &ListItem::customBodyValue>("ListItem.CustomBody",
                                                        Invalidation::Measure);

protected:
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

    /// @brief 状态变化后通知外观实现。
    void visualStateChanged() override { visual_->stateChanged(view()); }
    /// @brief 指针按下交给外观实现（水波纹从按点长出来）。
    /// @param[in] position 按压点，控件本地坐标。
    void visualPressed(Point position) override { visual_->pressed(view(), position); }
    /// @brief 指针抬起交给外观实现。
    void visualReleased() override { visual_->released(view()); }

    /// @brief 收集本类声明的属性（设计 05 §3.4）。
    /// @param[out] properties 追加属性的列表。
    void collectProperties(std::vector<PropertyEntry>& properties) const override;

private:
    // 交给外观实现的输入快照；每次需要时按当前状态现做。
    style::ListItemView view() const;
    // 前置内容是子控件、由它自己绘制，实现给的画刷到不了它手里：把颜色写进它的
    // `currentColor` 是最短的通道。
    void applyLeadingColor();

    // 外观实现（绘制、度量、动画）由当前设计语言包提供，编译期选定；控件只转发状态。
    std::unique_ptr<style::ListItemVisual> visual_ = style::createListItemVisual(visualHost());
    std::string supporting_;
    std::string trailing_;
    bool selected_ = false;
    bool showDivider_ = false;
    bool customBody_ = false;
};

} // namespace jewel
