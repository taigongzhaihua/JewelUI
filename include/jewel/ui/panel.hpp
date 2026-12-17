#pragma once

/// @file
/// @brief 内置布局容器的基类 `Panel`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <utility>
#include <vector>

namespace jewel {

/// @brief 内置布局容器的基类（设计 05 §5.2）。
///
/// 容器只拥有子控件列表：如何测量与排列子控件由各容器自行决定，
/// 这里只放那些否则会被复制进每个容器的代码。
///
/// 容器不是控件：容器自身既不是 Tab 停靠点也不是指针目标，只有子控件是。
///
/// @par 生命周期
/// 容器通过 `Ref<Widget>` 持有子控件，`removeAll()` 或容器销毁时释放。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Panel : public Widget {
public:
    /// @brief 销毁容器并释放其子控件引用。
    ~Panel() override;

    /// @brief 禁止复制：容器身份与子控件所有权不可复制。
    Panel(const Panel&) = delete;

    /// @brief 禁止复制赋值：容器身份与子控件所有权不可复制。
    Panel& operator=(const Panel&) = delete;

    /// @brief 追加一个子控件。
    ///
    /// 追加顺序既是布局顺序，也是绘制顺序。
    /// @param[in] child 非空子控件；不得重复加入、形成环或同时属于另一个父节点。
    /// @return 自身引用，便于链式调用。
    Panel& add(Ref<Widget> child);

    /// @brief 依次追加 `children` 中的每个子控件。
    /// @param[in] children 按给定顺序追加的非空子控件，每项须满足 `add()` 的要求。
    /// @return 自身引用，便于链式调用。
    Panel& addAll(std::vector<Ref<Widget>> children);

    /// @brief 整体替换子控件列表。
    ///
    /// 容器没有其他内容，因此把 `Widget::setChildren()` 直接开放出来。
    using Widget::setChildren;

    /// @brief 移除全部子控件。
    void removeAll();

    /// @brief 子控件数量。
    /// @return 当前子控件个数。
    std::size_t childCount() const noexcept { return children().size(); }

    /// @brief 按下标取子控件。
    /// @param[in] index 子控件下标。
    /// @return 子控件引用；下标越界时为空引用。
    Ref<Widget> childAt(std::size_t index) const;

protected:
    /// @brief 构造容器；运行时状态由 `Widget` 建立。
    /// @param[in] dispatcher 容器所属的调度器。
    explicit Panel(Dispatcher& dispatcher);

    /// @brief 供声明式构建器使用的分离式构造。
    Panel() noexcept = default;
};

} // namespace jewel
