#pragma once

/// @file
/// @brief 元素到控件树协调器的内部接口。
///
/// 负责挂载、属性更新、子元素匹配与重排；由 `Window` 与控件库驱动（M3-S3.3/S3.5）。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <span>

#include "ui/widget_factory.hpp"

/// @brief JewelUI 顶层命名空间
namespace jewel {

/// @brief 声明式组件的公开基类
class Component;

/// @brief 元素协调的内部实现细节
namespace detail {

/// @brief 在模板挂载期间记录本层具名部件。
class TemplateAccess;

/// @brief 一次协调的统计结果
///
/// 对未变化的树执行协调时，除 `reused` 外各项均为 0。
struct ReconcileStats {
    std::size_t mounted = 0; ///< 因没有可匹配子控件而新建的控件数。
    std::size_t updated = 0; ///< 元素版本变化而打补丁的控件数。
    std::size_t unmounted = 0; ///< 离开树的控件数。
    std::size_t reused = 0; ///< 匹配到元素并保留的控件数。
    /// @brief 保留但需要移动的控件数
    ///
    /// 等于匹配数减去旧位置的最长递增子序列长度。
    std::size_t moved = 0;

    /// @brief 本次协调是否改变了树
    /// @return 无新增、更新与卸载时为 `false`。
    bool changed() const noexcept { return mounted != 0 || updated != 0 || unmounted != 0; }

    /// @brief 比较两次统计
    /// @return 全部计数相同时为 `true`。
    friend bool operator==(const ReconcileStats&, const ReconcileStats&) = default;
};

/// @brief 把声明式元素转换为保留控件，并在后续协调中打补丁
///
/// 匹配规则见设计 05 §4.2：带键子元素按键在全列表中匹配，无键子元素按类型
/// 与位置匹配。保留的子控件保持自身状态，重排只调整子控件顺序，因此列表
/// 重排不会重建控件。
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 协调器不持有控件所有权，控件由父控件或宿主持有。
class Reconciler {
public:
    /// @brief 构造协调器
    /// @param[in] registry 控件工厂注册表，必须比协调器活得久。
    explicit Reconciler(WidgetFactoryRegistry& registry = defaultWidgetRegistry());

    /// @brief 为元素构建全新的控件子树
    ///
    /// 新控件一律处于未加载状态。
    /// @param[in] element 根元素。
    /// @param[in] dispatcher 控件绑定的调度器。
    /// @param[out] parts 仅收集本次模板声明的具名部件，不跨入组件自己的构建树。
    /// @return 新建的根控件。
    Ref<Widget> mount(const Element& element, Dispatcher& dispatcher, TemplateAccess* parts = nullptr);

    /// @brief 让父控件及其子树与元素保持一致
    ///
    /// 组件按自身的 `build()` 重建，不使用元素的子元素；其余控件协调元素的
    /// 子元素。
    /// @param[in] element 目标元素。
    /// @param[in,out] parent 目标父控件。
    /// @return 本次协调的统计。
    ReconcileStats reconcile(const Element& element, Widget& parent);

    /// @brief 为直接托管的视图执行构建
    ///
    /// 宿主直接挂载现成控件（如 `ContentControl::content(Ref<Widget>)`）时绕过
    /// 元素协调，其中的组件永远不会构建；本函数执行待定或首次构建并报告结果。
    /// 普通控件不受影响。
    /// @param[in,out] view 被托管的视图。
    /// @return 本次协调的统计。
    ReconcileStats mountHosted(Widget& view);

    /// @brief 兜住整棵树里"请求了重建"的组件
    ///
    /// 组件重建只在被协调时发生，而协调只走元素路径；不经过元素、由数据驱动重建的
    /// 组件（重复器监听集合、列表项自己改状态）因此需要这一趟。祖先与后代按先序处理，
    /// 重建出来的子树同趟就能被检查。
    /// @param[in,out] root 子树的根控件。
    /// @return 本次协调的统计。
    ReconcileStats pumpRebuilds(Widget& root);

    /// @brief 把父控件的子控件协调为指定元素
    ///
    /// 元素无效时清空子控件；`Window` 等内容宿主使用它。
    /// @param[in] element 目标元素。
    /// @param[in,out] parent 目标父控件。
    /// @return 本次协调的统计。
    ReconcileStats reconcileChild(const Element& element, Widget& parent);

    /// @brief 最近一次协调的统计
    /// @return 统计结果的引用，在下一次协调前有效。
    const ReconcileStats& stats() const noexcept { return stats_; }

private:
    /// @brief 挂载单个元素
    /// @param[in] element 目标元素。
    /// @param[in] dispatcher 控件绑定的调度器。
    /// @param[in] loaded 是否按已加载状态创建。
    /// @return 新建的控件。
    Ref<Widget> mountElement(const Element& element, Dispatcher& dispatcher, bool loaded,
                             TemplateAccess* parts);

    /// @brief 用元素数据更新已有控件
    /// @param[in,out] widget 目标控件。
    /// @param[in] element 元素数据。
    void updateWidget(Widget& widget, const Element& element, TemplateAccess* parts);

    /// @brief 协调父控件的子控件
    /// @param[in,out] parent 目标父控件。
    /// @param[in] elements 目标子元素。
    void reconcileChildren(Widget& parent, std::span<const Element> elements,
                           TemplateAccess* parts = nullptr);

    /// @brief 按构建函数重建组件的子树
    /// @param[in,out] component 目标组件。
    void rebuildComponent(Component& component);

    /// @brief `pumpRebuilds()` 的递归体，累加进 `stats_`。
    /// @param[in,out] widget 当前子树根。
    void pumpPendingRebuilds(Widget& widget);

    /// @brief 通知控件已挂载
    /// @param[in] widget 已挂载的控件。
    void notifyMounted(Widget& widget);

    /// @brief 通知控件已卸载
    /// @param[in] widget 已卸载的控件。
    void notifyUnmounted(Widget& widget);

    WidgetFactoryRegistry& registry_; ///< 控件工厂注册表。
    ReconcileStats stats_; ///< 最近一次协调的统计。
};

} // namespace detail

} // namespace jewel
