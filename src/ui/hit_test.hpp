#pragma once

/// @file
/// @brief 命中测试与命中路径解析的内部接口。
///
/// 除命中结果本身，还提供输入路由需要的路径：从根到命中控件的链，以及每个
/// 控件自己的局部坐标点。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/widget.hpp>

#include <vector>

/// @brief 命中测试的内部实现细节
namespace jewel::detail {

/// @brief 命中路径上的一环：控件及其局部坐标点
struct HitPathEntry {
    Ref<Widget> widget; ///< 该环的控件，持有一个强引用。
    Point localPoint; ///< 命中点在控件自身坐标中的位置，单位 DIP。
    HitPart part = HitPart::None; ///< 命中的部位，由最深一层的控件决定。
};

/// @brief 从根到命中控件的路径
///
/// 路径按根到目标排列，最后一项是点位下最上层的控件。
/// @param[in] root 命中测试的根控件，必须已完成布局。
/// @param[in] localPoint 相对 `root` 的点，单位 DIP。
/// @param[in] options 命中测试选项。
/// @return 命中路径；未命中任何控件时为空。
std::vector<HitPathEntry>
hitTestPath(Widget& root, Point localPoint, const HitTestOptions& options = {});

/// @brief 为已知控件解析它在窗口中的链路
///
/// 用于刚刚失去悬停或指针捕获的控件：它逻辑上仍位于 `windowPoint` 之下但已
/// 不在指针命中范围内。
/// @param[in] root 路径的根控件。
/// @param[in] target 需要解析链路的控件。
/// @param[in] windowPoint 相对窗口的点，单位 DIP。
/// @return 从根到 `target` 的路径；`target` 未挂载到 `root` 时为空。
std::vector<HitPathEntry> resolvePath(Widget& root, Widget& target, Point windowPoint);

/// @brief `Widget::hitTestCore` 的友元访问入口
///
/// 命中测试核心保持受保护，避免控件作者覆写后破坏路径计算。
/// @par 线程安全
/// 仅限 UI 线程。
class HitTestAccess {
public:
    /// @brief 调用控件的命中测试核心
    /// @param[in] widget 目标控件。
    /// @param[in] localPoint 相对控件的点，单位 DIP。
    /// @param[in] options 命中测试选项。
    /// @param[out] result 命中结果；命中时写入命中的子控件与局部坐标。
    /// @return 命中时为 `true`。
    static bool core(const Widget& widget,
                     Point localPoint,
                     const HitTestOptions& options,
                     HitTestResult& result) {
        return widget.hitTestCore(localPoint, options, result);
    }
};

} // namespace jewel::detail
