#pragma once

/// @file
/// @brief 子树由构建函数产出的控件 `Component`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/ui/widget.hpp>

#include <functional>
#include <utility>

namespace jewel {

/// @brief 组件私有状态的内部访问通道。
namespace detail {

/// @brief 协调器使用的 `Component` 内部访问入口。
class ComponentAccess;

} // namespace detail

/// @brief 子树由 `build()` 函数产出的控件（设计 05 §3.3）。
///
/// 状态存放在成员中：`setState()` 修改状态并请求重建，协调器在下一趟调用 `build()`，
/// 把返回的元素协调为组件唯一的子节点；在此之前 `invalidate()` 只记录请求，
/// 因此构建过程没有副作用。
///
/// @par 生命周期
/// 组件由 `Ref<T>` 持有，子树的元素只在协调期间由框架引用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Component : public Widget {
public:
    /// @brief 销毁组件并卸载其子树。
    ~Component() override;

    /// @brief 禁止复制：组件身份与状态不可复制。
    Component(const Component&) = delete;

    /// @brief 禁止复制赋值：组件身份与状态不可复制。
    Component& operator=(const Component&) = delete;

    /// @brief 请求在下一趟协调时重建子树。
    void invalidate();

    /// @brief 执行 `mutate` 修改状态，然后请求重建。
    /// @param[in] mutate 修改成员状态的函数，在 UI 线程同步执行。
    void setState(std::function<void()> mutate);

    /// @brief 是否需要重建子树。
    ///
    /// 首次构建之前以及 `invalidate()` 到下次重建之间为 `true`：新建组件从未产出
    /// 子树，因此第一趟必定构建，否则直接承载的组件会一直为空。
    /// @return 需要重建时为 `true`。
    bool rebuildRequested() const noexcept { return rebuildRequested_ || !built_; }

    /// @brief 至今请求过的重建次数；供诊断与测试使用。
    /// @return 单调递增的重建版本号。
    std::uint64_t buildVersion() const noexcept { return buildVersion_; }

    /// @brief 由协调器在调用 `build()` 前清除本轮请求，以保留构建期间的新请求。
    void clearRebuildRequest() noexcept {
        rebuildRequested_ = false;
        built_ = true;
    }

protected:
    /// @brief 构造组件；运行时状态由 `Widget` 建立。
    /// @param[in] dispatcher 组件所属的调度器。
    explicit Component(Dispatcher& dispatcher);

    /// @brief 构造不绑定调度器的组件。
    ///
    /// 子树完全由属性决定的组件（例如 `Repeat`）要能在元素里构造出来，因此保留一个
    /// 无参构造；协调器挂载时会用 `Dispatcher&` 重新造一个同类型的控件。
    Component() noexcept = default;

    /// @brief 在内边距盒内测量子树。
    ///
    /// 产出的子树就是组件的内容，它像内容控件一样在内边距盒内测量并排列；
    /// 没有这两个重写，组件会被测成零尺寸，子树永远不会参与布局。
    /// @param[in] availableSize 可用尺寸，单位 DIP。
    /// @return 期望尺寸，单位 DIP。
    Size measure(Size availableSize) override;

    /// @brief 把子树排列进内边距盒。
    /// @param[in] finalRect 最终矩形，单位 DIP。
    void arrange(Rect finalRect) override;

    /// @brief 构建子树；在 UI 线程调用。
    /// @return 组件的唯一子元素。
    virtual Element build() = 0;

    /// @brief 产出的子树挂载完成后调用。
    virtual void onMounted() {}

    /// @brief 产出的子树卸载之前调用。
    virtual void onUnmounted() {}

private:
    friend class detail::ComponentAccess;

    bool rebuildRequested_ = false;
    bool built_ = false;
    std::uint64_t buildVersion_ = 0;
};

} // namespace jewel
