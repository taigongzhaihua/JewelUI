#pragma once

/// @file
/// @brief 导航容器 `Frame`：单页面宿主 + 后退/前进历史。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/element.hpp>

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace jewel {

/// @brief 导航方向。
enum class NavigationDirection : std::uint8_t {
    New,     ///< 导航到新页面。
    Back,    ///< 后退。
    Forward, ///< 前进。
};

/// @brief 一次导航事件的参数。
struct NavigationEventArgs {
    NavigationDirection direction = NavigationDirection::New; ///< 导航方向。
    Element from;   ///< 导航前的页面元素；没有当前页时为空元素。
    Element to;     ///< 目标页面元素。
    bool cancel = false; ///< 在 `onNavigating` 里置真可取消本次导航。
};

/// @brief 单页面导航容器（设计 05 §7.2.1）。
///
/// `Frame` 只展示一个页面并维护历史日志：`navigateTo()` 把当前页压入后退栈并清空前进栈，
/// `goBack()`/`goForward()` 在两栈之间往返。页面的挂载、隐藏保活、焦点清理与卸载交给内部
/// 的页面承载件，因此后退/前进会保留页面控件与页内状态，只有历史项被丢弃时才卸载。
///
/// `Frame` 没有自带的前进/后退按钮：那是应用界面的事，按钮调用这里的 `goBack()`/
/// `goForward()` 即可。`onNavigating` 里可以取消一次导航；取消时不改历史、不换页。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；页面元素随历史项保存，页面控件由承载件持有。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Frame : public Control {
public:
    /// @brief 导航事件处理器。
    using NavigationHandler = std::function<void(NavigationEventArgs&)>;

    /// @brief 构造空导航容器。
    Frame();

    /// @brief 在指定调度器上构造空导航容器。
    /// @param[in] dispatcher 绑定到 UI 线程的调度器。
    explicit Frame(Dispatcher& dispatcher);

    /// @brief 销毁导航容器。
    ~Frame() override;

    /// @brief 该类型的运行时标识。
    /// @return `Frame` 的 `TypeId`。
    static TypeId typeTag() noexcept { return typeIdOf<Frame>(); }

    /// @brief 实例的运行时类型标识。
    /// @return 恒为 `typeTag()`。
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(Frame)

    /// @brief 导航到一个页面：当前页进后退栈，清空前进栈。
    /// @param[in] page 页面根元素（通常是 `Page`）；空元素直接返回 `false`。
    /// @return 导航已发生为 `true`；被 `onNavigating` 取消为 `false`。
    bool navigateTo(Element page);

    /// @brief 在当前 Frame 的调度器上构造并导航到派生页面，历史记录保留原实例。
    /// @tparam TPage 构造函数首个参数为 `Dispatcher&` 的 Page 派生类。
    /// @tparam Args 页面构造函数其余参数的类型。
    /// @param[in] args 转发给页面构造函数的其余参数。
    /// @return 已导航为 `true`；导航被取消时为 `false`。
    template <std::derived_from<Page> TPage, class... Args>
    bool navigateTo(Args&&... args) {
        return navigatePage(Ref<Page>(new TPage(pageDispatcher(), std::forward<Args>(args)...)));
    }

    /// @brief 当前已挂载的页面实例。
    /// @return 由历史项持有的页面；尚未挂载或根控件不是 Page 时为空。
    Page* currentPageView() const;

    /// @brief 是否可以后退。
    /// @return 后退栈非空时为 `true`。
    bool canGoBack() const;

    /// @brief 是否可以前进。
    /// @return 前进栈非空时为 `true`。
    bool canGoForward() const;

    /// @brief 后退到上一个页面。
    /// @return 发生了导航为 `true`；没有后退项或被取消为 `false`。
    bool goBack();

    /// @brief 前进到下一个页面。
    /// @return 发生了导航为 `true`；没有前进项或被取消为 `false`。
    bool goForward();

    /// @brief 清空后退与前进历史（释放这些历史项的页面，保留当前页）。
    void clearHistory();

    /// @brief 当前页面元素。
    /// @return 当前页面元素；没有当前页时为空元素。
    Element currentPage() const;

    /// @brief 是否有当前页。
    /// @return 有当前页时为 `true`。
    bool hasPage() const;

    /// @brief 后退栈深度。
    /// @return 可后退的步数。
    std::size_t backDepth() const;

    /// @brief 前进栈深度。
    /// @return 可前进的步数。
    std::size_t forwardDepth() const;

    /// @brief 设置导航前回调（可取消）。
    /// @param[in] handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    Frame& onNavigating(NavigationHandler handler);

    /// @brief 设置导航完成后回调。
    /// @param[in] handler 回调；传空函数清除。
    /// @return 自身引用，便于链式调用。
    Frame& onNavigated(NavigationHandler handler);

protected:
    /// @brief 保存导航前后回调。
    /// @return 导航事件载荷。
    std::shared_ptr<const detail::ElementPayload> snapshotPayload() const override;

    /// @brief 页面承载件给出期望尺寸。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把页面承载件排进内容盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 模板实例化后取回页面承载件部件。
    void onApplyTemplate() override;

    /// @brief 默认模板：一个铺满的页面承载件（`PART_PageHost`）。
    /// @return 控件模板。
    ControlTemplate buildDefaultTemplate() const override;

private:
    class Impl;
    Dispatcher& pageDispatcher() const;
    bool navigatePage(Ref<Page> page);
    bool navigate(Element page, Ref<Page> instance);

    void ensureParts();

    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
