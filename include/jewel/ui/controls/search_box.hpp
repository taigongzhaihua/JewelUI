#pragma once

/// @file
/// @brief 搜索框 `SearchBox`：胶囊容器 + 单行文本编辑 + 前置搜索图标 + 清除按钮。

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
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/property_descriptor.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

/// @brief 搜索框（设计 05 §7.1.23）。
///
/// 一个胶囊形容器，左侧是搜索图标，中间是单行文本编辑，右侧在有文本时出现清除按钮。
/// 文本编辑（光标、选区、撤销、剪贴板、输入法、默认右键菜单）全部交给内部子文本框，
/// 它使用 `"bare"` 变体只画正文；本控件负责容器外观、图标、清除按钮与回调。
///
/// @par 文本与回调
/// `text()` 是唯一的事实来源。程序化写入 `text()` 与调用 `clear()` 会走属性通道并通知
/// `TextProperty` 的观察者，但**不**调用 `onTextChanged`；`onTextChanged(const std::string&)`
/// 只在用户编辑（键入、删除、撤销、输入法提交）或点击清除按钮/Esc 清空时调用。
/// `onSubmit(const std::string&)` 在 `Enter`、`applyCommand` 或调用 `submit()` 时调用。
///
/// @par 键盘与指针
/// 焦点落在内部文本框上（整只控件只有一个焦点停靠点）。`Enter`/小键盘 `Enter` 提交；
/// 有文本时 `Esc` 清空，文本为空时留给外层处理（例如关闭对话框）；其余按键与编辑操作
/// 都归文本框。点击搜索框上不属于文本框的区域（图标、清除按钮或留白）会把焦点交给
/// 内部文本框。
///
/// @par 清除按钮
/// 尾部清除按钮是包按自己的令牌画出来的（`SearchBoxVisual`），不是子控件：只在有文本时
/// 出现，命中与悬停由视觉契约给出；在按钮上按下并松开才清空一次。
///
/// @par 禁用
/// `enabled(false)` 会同步禁用内部文本框并吞掉指针/键盘事件；清除按钮与提交都不再响应。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；回调在控件存活期间有效。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API SearchBox : public Control {
public:
    /// @brief 文本变化回调类型。
    ///
    /// 只在用户操作改变文本之后调用；参数是新的文本。
    using TextHandler = std::function<void(const std::string&)>;

    /// @brief 提交回调类型。
    ///
    /// 参数是提交时的文本。
    using SubmitHandler = std::function<void(const std::string&)>;

    /// @brief 构造空文本的搜索框。
    SearchBox();

    /// @brief 以初始文本构造搜索框。
    /// @param text 初始文本；不触发 `onTextChanged`。
    explicit SearchBox(std::string text);

    /// @brief 在指定调度器上构造搜索框。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit SearchBox(Dispatcher& dispatcher);

    /// @brief 销毁搜索框。
    ~SearchBox() override;

    /// @brief 该类型的运行时标识。
    /// @return `SearchBox` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<SearchBox>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SearchBox)

    /// @brief 设置文本，不触发 `onTextChanged`。
    /// @param value 新文本。
    /// @return 自身引用，便于链式调用。
    SearchBox& text(std::string value);

    /// @brief 当前文本。
    /// @return 文本引用。
    const std::string& text() const noexcept;

    /// @brief 设置空文本时显示的占位文本（转发给内部文本框）。
    /// @param value 占位文本；空串表示不显示。
    /// @return 自身引用，便于链式调用。
    SearchBox& placeholder(std::string value);

    /// @brief 当前占位文本。
    /// @return 占位文本；默认空。
    const std::string& placeholder() const noexcept { return placeholder_; }

    /// @brief 设置外观样式名。
    ///
    /// 空字符串与 `"filled"` 为 MD3 胶囊填充样式；`"outlined"` 为描边样式。
    /// @param value 样式名。
    /// @return 自身引用，便于链式调用。
    SearchBox& variant(std::string value);

    /// @brief 当前外观样式名。
    /// @return 样式名；默认空。
    const std::string& variant() const noexcept { return variant_; }

    /// @brief 是否有文本。
    /// @return 文本非空时为 `true`。
    bool hasText() const noexcept;

    /// @brief 程序化清空文本：走属性通道，但不触发 `onTextChanged`。
    void clear();

    /// @brief 触发一次提交：调用 `onSubmit()` 并传递当前文本。
    void submit();

    /// @brief 设置用户改变文本后的回调。
    /// @param handler 用户编辑或清除后调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    SearchBox& onTextChanged(TextHandler handler);

    /// @brief 设置提交回调。
    /// @param handler 按 `Enter` 或调用 `submit()` 时调用的处理器；传空函数清除回调。
    /// @return 自身引用，便于链式调用。
    SearchBox& onSubmit(SubmitHandler handler);

private:
    void initField(Dispatcher* dispatcher);
    void writeText(std::string value);
    void writePlaceholder(std::string value);
    void writeVariant(std::string value);
    // 把文本写进内部文本框并绕开字段观察者回调（程序化写入与用户清除共用）。
    void applyFieldText(std::string value);
    // 字段自身发出的用户编辑通知：同步外观、转发属性通知并调用回调。
    void onFieldTextEdited(const std::string& value);
    // 用户操作清空：清空文本、通知属性观察者并调用 `onTextChanged()`。
    void clearFromUser();
    void focusField();
    void setHovered(bool hovered);
    void setClearState(bool hovered, bool pressed);
    void setFocused(bool focused);
    void syncVisual();
    style::SearchBoxView view() const;
    // 属性键的读取函数必须按值返回（见 `makeProperty` 契约）。
    std::string textValue() const { return text(); }
    std::string placeholderValue() const { return placeholder_; }
    std::string variantValue() const { return variant_; }

    TextHandler changed_;
    SubmitHandler submitted_;
    std::string placeholder_;
    std::string variant_;
    // 文本编辑交给内部文本框；整只控件只有一个焦点停靠点（落在子文本框上）。
    Ref<TextBox> field_;
    // 订阅必须比字段先销毁（反向析构顺序：声明在字段之后）。
    Subscription fieldTextSubscription_;
    bool applyingText_ = false;
    bool hovered_ = false;
    bool focused_ = false;
    bool clearHovered_ = false;
    bool clearPressed_ = false;
    // 外观实现（容器、图标与清除按钮）由当前设计语言包提供，编译期选定。
    detail::VisualSlot<style::createSearchBoxVisual> visual_{visualHost()};

public:
    // 属性标识（设计 05 §3.4）。
    /// @brief 属性标识：当前文本。
    ///
    /// 写入该键更新内部文本框但不触发 `onTextChanged`；`Element` 值与 `Binding` 都经由
    /// 它写入。
    /// @param Text 名称实参 `"SearchBox.Text"` 的末段，仅参与标识比较。
    /// @param Measure 失效实参，写入后触发重新测量。
    /// @return 以 `"SearchBox.Text"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> TextProperty =
        detail::makeProperty<std::string, SearchBox, &SearchBox::writeText,
                             &SearchBox::textValue>("SearchBox.Text", Invalidation::Measure);

    /// @brief 属性标识：占位文本。
    /// @param Placeholder 名称实参 `"SearchBox.Placeholder"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"SearchBox.Placeholder"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> PlaceholderProperty = detail::makeProperty<
        std::string, SearchBox, &SearchBox::writePlaceholder, &SearchBox::placeholderValue>(
        "SearchBox.Placeholder", Invalidation::Paint);

    /// @brief 属性标识：外观样式名。
    /// @param Variant 名称实参 `"SearchBox.Variant"` 的末段，仅参与标识比较。
    /// @param Paint 失效实参，写入后触发重绘。
    /// @return 以 `"SearchBox.Variant"` 为名的属性标识。
    static inline const PropertyDescriptor<std::string> VariantProperty = detail::makeProperty<
        std::string, SearchBox, &SearchBox::writeVariant, &SearchBox::variantValue>(
        "SearchBox.Variant", Invalidation::Paint);

protected:
    Size measure(Size availableSize) override;
    void arrange(Rect finalRect) override;
    void paint(PaintContext& context) override;
    void onPointerEvent(PointerEventArgs& args) override;
    void onKeyEvent(KeyEventArgs& args) override;
    void onFocusChanged(FocusEventArgs& args) override;
    void onEnabledChanged(bool enabled) override;
    void collectProperties(std::vector<PropertyEntry>& properties) const override;
    void applyCommand(const Command& command) override;
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;
    void applyElement(const detail::ElementPayload& payload) override;
    /// @brief 命中区域：胶囊容器轮廓。
    /// @return 控件本地坐标下的胶囊形状。
    Shape surfaceGeometry() const override;
};

} // namespace jewel
