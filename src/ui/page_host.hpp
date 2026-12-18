#pragma once

/// @file
/// @brief 页面承载件 `PageHost`：`Frame` 与 `TabControl` 共用的页面挂载、切换与保活。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <vector>

#include "ui/reconciler.hpp"

namespace jewel {

/// @brief 模板里页面承载件（`PageHost`）的部件名。
inline constexpr std::string_view kPageHostPart = "PART_PageHost";

/// @brief 页面承载件：为一组页面槽提供懒挂载、切换、保活与释放。
///
/// `Frame` 与 `TabControl` 共用这一件：控件自己决定"哪个槽是当前页"（历史栈或选中项），
/// `PageHost` 只负责把该槽的页面 Element 物化成子控件、按内容盒测量排列、隐藏/显示以及
/// 真正移除时的卸载。保活的槽以 `Visibility::Collapsed` 留在树里：页面控件与页内状态
/// 都保留，但不参与布局、命中与焦点链。
///
/// @par 线程安全
/// 仅限 UI 线程。
class PageHost final : public Widget {
public:
    /// @brief 没有活动槽的取值。
    static constexpr std::size_t kNoSlot = static_cast<std::size_t>(-1);

    /// @brief 构造空的页面承载件。
    PageHost() noexcept = default;

    /// @brief 在指定调度器上构造空的页面承载件。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit PageHost(Dispatcher& dispatcher);

    /// @brief 销毁承载件并卸载所有页面。
    ~PageHost() override;

    /// @brief 该类型的运行时标识。
    /// @return `PageHost` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<PageHost>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(PageHost)

    /// @brief 新建一个页面槽（不立即挂载页面）。
    /// @param[in] page 页面根元素；可以是空元素。
    /// @param[in] instance 已构造的页面，提供时不再通过元素工厂重建。
    /// @return 槽标识。
    std::size_t createSlot(Element page, Ref<Widget> instance = {});

    /// @brief 更新槽的页面元素。
    ///
    /// 已挂载的槽就地重新协调：根控件类型不变时复用页面控件与页内状态。
    /// @param[in] slot 槽标识。
    /// @param[in] page 新的页面根元素。
    void updateSlot(std::size_t slot, Element page);

    /// @brief 激活一个槽：挂载（如尚未挂载）、显示它并隐藏其他槽。
    /// @param[in] slot 槽标识；`kNoSlot` 表示没有活动页（全部隐藏）。
    void activate(std::size_t slot);

    /// @brief 真正卸载并移除一个槽。
    /// @param[in] slot 槽标识。
    void releaseSlot(std::size_t slot);

    /// @brief 卸载并移除全部槽。
    void clear();

    /// @brief 当前活动槽。
    /// @return 槽标识；没有活动页时为 `kNoSlot`。
    std::size_t activeSlot() const noexcept { return active_; }

    /// @brief 槽是否存在。
    /// @param[in] slot 槽标识。
    /// @return 存在时为 `true`。
    bool hasSlot(std::size_t slot) const;

    /// @brief 槽当前的页面元素。
    /// @param[in] slot 槽标识。
    /// @return 页面元素；不存在时为空元素。
    const Element& slotPage(std::size_t slot) const;

    /// @brief 槽已挂载的页面根控件（若已挂载）。
    /// @param[in] slot 槽标识。
    /// @return 页面根控件引用；未挂载或不存在时为空引用。
    Ref<Widget> slotView(std::size_t slot) const;

protected:
    /// @brief 只在可见槽上测量（保活槽是折叠的）。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把可见槽排进内容盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

private:
    struct Slot {
        std::size_t id = kNoSlot;
        Element page;
        Ref<Widget> instance;
        Ref<Widget> host;
        bool mounted = false;
    };

    Slot* find(std::size_t id);
    const Slot* find(std::size_t id) const;
    void ensureHost(Slot& slot);
    void mountIfNeeded(Slot& slot);
    void reconcile(Slot& slot);
    void clearFocusInside(Widget& root);

    std::vector<Slot> slots_;
    std::size_t active_ = kNoSlot;
    detail::Reconciler reconciler_;
};

} // namespace jewel
