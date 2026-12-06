#pragma once

/// @file
/// @brief `Widget` 的友元访问入口与控件树辅助函数。
///
/// 协调器与布局/绘制遍历通过这些入口驱动控件，而不扩大公开 API；
/// `Widget` 内部声明了 `friend class WidgetAccess`。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/component.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "ui/element_internal.hpp"

/// @brief 控件私有状态与树辅助函数的内部实现细节
namespace jewel::detail {

/// @brief 接管一个控件引用
///
/// `Ref(T*)` 会接管一个已有引用，因此先增加计数；`nullptr` 返回空句柄。
/// @param[in] widget 目标控件，可为 `nullptr`。
/// @return 持有该引用的句柄。
inline Ref<Widget> acquireWidget(Widget* widget) {
    if (widget == nullptr) {
        return {};
    }
    widget->addRef();
    return Ref<Widget>(widget);
}

/// @brief 按绘制顺序排列子控件
///
/// 先按 z 序升序，相同 z 序保持声明顺序；命中测试与输入路由按相反顺序遍历，
/// 因为最后绘制的子控件位于最上层。
/// @param[in] children 子控件列表。
/// @return 指向子控件的裸指针，仅在 `children` 存活期间有效。
inline std::vector<Widget*> paintOrder(std::span<const Ref<Widget>> children) {
    std::vector<Widget*> ordered;
    ordered.reserve(children.size());
    for (const Ref<Widget>& child : children) {
        ordered.push_back(child.get());
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* lhs, const Widget* rhs) {
        return lhs->zIndex() < rhs->zIndex();
    });
    return ordered;
}

/// @brief 控件私有状态的框架访问入口
///
/// 只暴露协调器与布局/绘制遍历需要的最小操作，每个方法都转发到 `Widget` 的
/// 同名私有成员。
/// @par 线程安全
/// 仅限 UI 线程。
class WidgetAccess {
public:
    /// @brief 替换控件的子控件
    /// @param[in,out] widget 目标控件。
    /// @param[in] children 新的子控件，所有权转交控件。
    static void setChildren(Widget& widget, std::vector<Ref<Widget>> children) {
        widget.setChildren(std::move(children));
    }

    /// @brief 应用元素载荷
    /// @param[in,out] widget 目标控件。
    /// @param[in] payload 元素载荷。
    static void applyElement(Widget& widget, const ElementPayload& payload) {
        widget.applyElement(payload);
    }

    /// @brief 把一条附加布局属性写入已挂载的控件
    ///
    /// `storeAttachedValue` 会忽略未变化的值，因此完全相同的重建不会触发失效。
    /// @param[in,out] widget 目标控件。
    /// @param[in] property 属性标识。
    /// @param[in] value 属性值。
    static void applyAttachment(Widget& widget, TypeId property, AttachedValue value) {
        widget.storeAttachedValue(property, value);
    }

    /// @brief 最近应用到控件的元素版本
    /// @param[in] widget 目标控件。
    /// @return 版本号；从未应用过时为 0。
    static std::uint64_t appliedVersion(const Widget& widget) noexcept {
        return widget.appliedVersion_;
    }

    /// @brief 记录已应用的元素版本
    /// @param[in,out] widget 目标控件。
    /// @param[in] version 版本号。
    static void markAppliedVersion(Widget& widget, std::uint64_t version) noexcept {
        widget.appliedVersion_ = version;
    }

    /// @brief 应用元素命令
    /// @param[in,out] widget 目标控件。
    /// @param[in] command 命令。
    static void applyCommand(Widget& widget, const Command& command) {
        widget.applyCommand(command);
    }

    /// @brief 设置控件的已加载状态
    /// @param[in,out] widget 目标控件。
    /// @param[in] loaded 是否已加载。
    static void setLoaded(Widget& widget, bool loaded) { widget.setLoaded(loaded); }

    /// @brief 设置控件的 DPI 缩放
    /// @param[in,out] widget 目标控件。
    /// @param[in] dpiScale 新的 DPI 缩放。
    static void setDpiScale(Widget& widget, float dpiScale) { widget.setDpiScale(dpiScale); }

    /// @brief 清除控件的测量、排列与绘制失效标志
    /// @param[in,out] widget 目标控件。
    static void clearDirtyFlags(Widget& widget) {
        widget.clearMeasureDirty();
        widget.clearArrangeDirty();
        widget.clearPaintDirty();
    }

    /// @brief 取走并清除树上的变化标记
    ///
    /// 失效标志挂在树上（`Widget::bumpPropertyVersion()` 沿 `parent()` 走到根置位），
    /// 窗口只在取到标记时才产出新的一帧。
    /// @param[in,out] root 树根控件。
    /// @return 自上次取走以来有过变化时为 `true`。
    static bool takeFrameRequest(Widget& root) {
        const bool requested = root.frameRequested_;
        root.frameRequested_ = false;
        return requested;
    }
};

/// @brief 组件私有钩子的框架访问入口
///
/// 协调器通过它触发生命周期回调，而不把回调声明成公开成员。
/// @par 线程安全
/// 仅限 UI 线程。
class ComponentAccess {
public:
    /// @brief 调用组件的构建函数
    /// @param[in,out] component 目标组件。
    /// @return 组件生成的元素。
    static Element build(Component& component) { return component.build(); }

    /// @brief 通知组件已挂载
    /// @param[in,out] component 目标组件。
    static void notifyMounted(Component& component) { component.onMounted(); }

    /// @brief 通知组件已卸载
    /// @param[in,out] component 目标组件。
    static void notifyUnmounted(Component& component) { component.onUnmounted(); }
};

} // namespace jewel::detail
