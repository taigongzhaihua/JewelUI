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

namespace jewel {
/// @brief 具有控件级属性的声明来源。
class Control;
}

/// @brief 控件私有状态与树辅助函数的内部实现细节
namespace jewel::detail {

/// @brief 绘制遍历的接收者，定义在 `ui/paint_internal.hpp`
class PaintVisitor;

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

/// @brief 内容根：窗口被挂上的那个内容控件
///
/// 内容无论是元素还是现成控件，最后都成为窗口的**唯一**子节点；多于一个说明内容自己还
/// 有一层排版，它四周的留白与宽度上限就该由它自己声明，而不是这里的某一个孩子。
/// @param[in] host 承载内容的控件（通常是窗口）。
/// @return 内容根；没有内容或孩子不唯一时为空，不持有所有权。
inline const Widget* contentRoot(const Widget& host) noexcept {
    const std::span<const Ref<Widget>> children = host.children();
    return children.size() == 1 ? children.front().get() : nullptr;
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
    /// @brief 采集基础属性，稀疏模式按实际控件的默认组比较。
    /// @param[in] widget 提供实例值的控件。
    /// @param[out] properties 接收声明的属性表。
    /// @param[in] sparse 共享默认表；完整采集时为空。
    static void collectWidgetProperties(const Widget& widget, std::vector<PropertyEntry>& properties,
                                        const PropertyDefaults* sparse);

    /// @brief 按相同顺序采集控件及其基类属性。
    /// @param[in] control 提供实例值的控件。
    /// @param[out] properties 接收声明的属性表。
    /// @param[in] sparse 共享默认表；完整采集时为空。
    static void collectControlProperties(const Control& control, std::vector<PropertyEntry>& properties,
                                         const PropertyDefaults* sparse);

    /// @brief 问控件此刻要打开的上下文菜单
    ///
    /// 窗口在右键、`Shift+F10` 与 `showContextMenu()` 时沿父链问每一层（见
    /// `Widget::contextMenuForOpening`）：控件在这里按当前状态准备菜单，返回空表示
    /// 此刻没有菜单。
    /// @param[in,out] widget 目标控件。
    /// @return 菜单控件；此刻没有菜单时为空。
    static Ref<Widget> contextMenuForOpening(Widget& widget) {
        return widget.contextMenuForOpening();
    }

    /// @brief 问控件此刻要打开的点击浮层
    ///
    /// 控件被激活或 `showFlyout()` 时窗口问这一句（见 `Widget::flyoutForOpening`）：
    /// 控件在这里按当前状态准备浮层，返回空表示此刻没有浮层可开。
    /// @param[in,out] widget 目标控件。
    /// @return 浮层内容控件；此刻没有浮层时为空。
    static Ref<Widget> flyoutForOpening(Widget& widget) {
        return widget.flyoutForOpening();
    }

    /// @brief 通知控件挂在自己身上的浮层开合了
    /// @param[in,out] widget 宿主控件。
    /// @param[in] open 浮层刚打开为 `true`，刚收起为 `false`。
    static void flyoutChanged(Widget& widget, bool open) { widget.onFlyoutChanged(open); }

    /// @brief 在构造时声明子树由控件维护，不参与元素快照与外部协调。
    /// @param[in,out] widget 自行管理子树的控件。
    static void ownChildTree(Widget& widget) noexcept { widget.ownsChildTree_ = true; }

    /// @brief 查询子树是否由控件维护。
    /// @param[in] widget 目标控件。
    /// @return 外部声明不得替换子树时为真。
    static bool ownsChildTree(const Widget& widget) noexcept { return widget.ownsChildTree_; }

    /// @brief 替换控件的子控件
    /// @param[in,out] widget 目标控件。
    /// @param[in] children 新的子控件，所有权转交控件。
    static void setChildren(Widget& widget, std::vector<Ref<Widget>> children) {
        widget.setChildren(std::move(children));
    }

    /// @brief 替换子控件但不触发失效
    ///
    /// 布局期实例化行用的入口：测量已经在跑，这时把祖先弄脏只会让布局引擎再跑一趟
    /// （甚至原地打转）。父子链照常修正，只是不碰失效标志。
    /// @param[in,out] widget 目标控件。
    /// @param[in] children 新的子控件，所有权转交控件。
    static void setChildrenQuiet(Widget& widget, std::vector<Ref<Widget>> children) {
        widget.setChildrenQuiet(std::move(children));
    }

    /// @brief 取出即将迁往新模板宿主的内容，不触发离树退订。
    /// @param[in,out] host 原内容宿主；调用方须在同一次替换中接回全部子项。
    /// @return 保持加载状态和顺序的子项。
    static std::vector<Ref<Widget>> takeTemplateContent(Widget& host) {
        auto content = std::exchange(host.children_, {});
        for (const auto& child : content) {
            child->parent_ = nullptr;
            if (!child->theme_) {
                // 新宿主可能带有不同的继承主题，旧的测量和绘制结果不能沿用。
                ++child->propertyVersion_;
                ++child->subtreeStamp_;
                child->invalidateThemeTree();
            }
        }
        return content;
    }

    /// @brief 应用不可变行为载荷，命令覆盖过的回调在下一次协调时需要还原。
    /// @param[in,out] widget 目标控件。
    /// @param[in] element 当前声明。
    /// @return 是否重新应用了载荷。
    static bool applyPayload(Widget& widget, const Element& element) {
        const auto payload = ElementAccess::payload(element);
        if (!payload) {
            widget.appliedPayload_.reset();
            return false;
        }
        const auto* command = element.command();
        if (element.version() == 0 || (command && *command)) {
            widget.appliedPayload_.reset();
        } else {
            if (widget.appliedPayload_.lock() == payload) {
                return false;
            }
            widget.appliedPayload_ = payload;
        }
        if (const auto* events = dynamic_cast<const EventPayload*>(payload.get())) {
            if (events->base) {
                widget.applyElement(*events->base);
            }
            for (const auto& handler : events->handlers) {
                handler.second(widget);
            }
        } else {
            widget.applyElement(*payload);
        }
        return true;
    }

    /// @brief 先断开失效的声明订阅，保留实例绑定，暂停可复用的声明订阅。
    /// @param[in,out] widget 目标控件。
    /// @param[in] declared 本次声明的属性表。
    /// @param[in] sameTable 是否仍使用上次的不可变表。
    static void prepareDeclaredBindings(Widget& widget, std::span<const PropertyEntry> declared,
                                        bool sameTable);

    /// @brief 上一次应用的元素属性声明
    /// @param[in] widget 目标控件。
    /// @return 属性表；从未应用过时为空。
    static std::shared_ptr<const PropertyTable>
    declaredProperties(const Widget& widget) noexcept {
        return widget.declaredProperties_;
    }

    /// @brief 上次同表协调中需再次应用的条目。
    /// @param[in] widget 目标控件。
    /// @return 按声明位置排列的位掩码；全 1 时使用普通比较。
    static std::uint64_t propertyReplayMask(const Widget& widget) noexcept {
        return widget.propertyReplayMask_;
    }

    /// @brief 记下这次应用的元素属性声明
    /// @param[in,out] widget 目标控件。
    /// @param[in] element 只保留属性表，不延长子元素、命令和载荷的生命周期。
    /// @param[in] replayMask 仅适用于该不可变表的重放掩码。
    static void setDeclaredProperties(Widget& widget, const Element& element, std::uint64_t replayMask) {
        const auto* data = ElementAccess::get(element);
        widget.declaredProperties_ = data ? data->properties : nullptr;
        widget.propertyReplayMask_ = replayMask;
        widget.restoreDeclaredBindings_ = false;
    }

    /// @brief 判断是否需要检查附加配置。
    /// @param[in] widget 目标控件。
    /// @return 至少存在一项附加值时为真。
    static bool hasAttachments(const Widget& widget) noexcept {
        return !widget.attached_.empty();
    }

    /// @brief 仅清理旧声明拥有、本次已删除的附加属性。
    /// @param[in,out] widget 目标控件。
    /// @param[in] previous 上一次声明。
    /// @param[in] declared 本次声明。
    static void clearRemovedAttachments(Widget& widget, std::span<const PropertyEntry> previous,
                                        std::span<const PropertyEntry> declared) {
        if (widget.attached_.empty()) {
            return;
        }
        for (const auto& entry : previous) {
            if (widget.hasAttached(*entry.key) &&
                std::ranges::find(declared, entry.key, &PropertyEntry::key) == declared.end()) {
                widget.clearAttached(*entry.key);
            }
        }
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
    /// 失效标志挂在树上（`Widget::propagateInvalidation()` 沿 `parent()` 走到根置位），
    /// 窗口只在取到标记时才产出新的一帧。
    /// @param[in,out] root 树根控件。
    /// @return 自上次取走以来有过变化时为 `true`。
    static bool takeFrameRequest(Widget& root) {
        const bool requested = root.frameRequested_;
        root.frameRequested_ = false;
        return requested;
    }

    /// @brief 树上是否还有待重跑的布局
    ///
    /// 控件自己改了期望尺寸（文本、字号、间距）时只置脏标记，窗口的帧循环据此补一次
    /// 布局；否则控件会一直停在旧尺寸上，直到窗口缩放这类强制路径才重排。只改排列
    /// （滚动的偏移）同样要跑布局，所以排列脏位也算数。
    /// @param[in] root 树根控件。
    /// @return 有节点等待重新测量或排列时为 `true`。
    static bool layoutRequested(const Widget& root) noexcept {
        return root.measureDirty_ || root.arrangeDirty_;
    }

    /// @brief 计算绘制和裁剪共同使用的局部到父级变换。
    /// @param[in] widget 待绘制的控件。
    /// @return 包含变换支点与布局偏移的变换。
    static Transform2D paintTransform(const Widget& widget) noexcept {
        const Point origin = widget.transformOrigin_.resolve(widget.localBounds());
        return Transform2D::around(origin, widget.transform_)
            .then(Transform2D::translation(Point{widget.layoutBounds_.x, widget.layoutBounds_.y}));
    }

    /// @brief 按绘制顺序遍历控件树
    ///
    /// 遍历只负责变换、裁剪、图层的压栈顺序与子控件次序；具体的产出交给接收者，
    /// 因此同一套顺序既能录成扁平显示列表，也能直接解释成场景条目。
    /// @param[in,out] root 树根控件。
    /// @param[in,out] visitor 绘制接收者。
    static void visitPaint(Widget& root, PaintVisitor& visitor);

    /// @brief 通知控件"可见窗口变了"
    /// @param[in,out] widget 目标控件。
    static void notifyViewportChanged(Widget& widget) { widget.onViewportChanged(); }

    /// @brief 子树的变化计数
    ///
    /// 布局、绘制、合成失效或槽位变化都会让该计数前进；场景缓存据此判断整棵子树能否沿用
    /// 上一帧的条目。
    /// @param[in] widget 目标控件。
    /// @return 计数；只会递增。
    static std::uint64_t subtreeStamp(const Widget& widget) noexcept {
        return widget.subtreeStamp_;
    }

    /// @brief 子树内容与相对布局的变化计数
    ///
    /// 纯槽位原点移动不会让本控件自身的计数前进，场景缓存据此把整段条目按平移复用。
    /// @param[in] widget 目标控件。
    /// @return 计数；只会递增。
    static std::uint64_t contentStamp(const Widget& widget) noexcept {
        return widget.contentStamp_;
    }

    /// @brief 控件的进程内唯一标识
    /// @param[in] widget 目标控件。
    /// @return 唯一标识，用于排除控件销毁后地址被复用造成的缓存误命中。
    static std::uint64_t uniqueId(const Widget& widget) noexcept { return widget.uniqueId_; }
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
