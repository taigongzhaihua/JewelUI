#pragma once

/// @file
/// @brief 控件工厂注册表的内部接口。
///
/// 协调器用它把元素类型转换为保留控件；控件在启动时注册自身（M3-S3.5 通过
/// 公开控件基类暴露该能力），测试也可以注册自己的类型。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

/// @brief 控件工厂的内部实现细节
namespace jewel::detail {

/// @brief 元素类型到控件工厂的映射表
///
/// 注册表不持有工厂创建的控件；工厂只负责创建未加载的空控件。
/// @par 线程安全
/// 注册应在首次协调前完成；注册完成后只读访问是安全的。
class WidgetFactoryRegistry {
public:
    /// @brief 控件工厂签名：创建指定类型的空控件
    /// @param[in] dispatcher 控件绑定的调度器。
    /// @return 新建的控件，调用方持有其一个引用。
    using Factory = std::function<Ref<Widget>(Dispatcher&)>;

    /// @brief 为类型注册工厂
    ///
    /// 同一类型重复注册会替换原有条目；`name` 只用于诊断。
    /// @param[in] type 元素类型标识。
    /// @param[in] name 诊断名称。
    /// @param[in] factory 控件工厂。
    void add(TypeId type, std::string name, Factory factory);

    /// @brief 为可由调度器构造的控件注册工厂
    /// @tparam T 控件类型，必须能转换为 `Widget`。
    /// @param[in] type 元素类型标识。
    /// @param[in] name 诊断名称。
    /// @return 无返回值；注册结果体现在注册表中。
    template <class T>
    void add(TypeId type, std::string name) {
        add(type, std::move(name), [](Dispatcher& dispatcher) -> Ref<Widget> {
            return Ref<Widget>(new T(dispatcher));
        });
    }

    /// @brief 判断类型是否已注册
    /// @param[in] type 元素类型标识。
    /// @return 已注册时为 `true`。
    bool contains(TypeId type) const;

    /// @brief 创建控件
    /// @param[in] type 元素类型标识。
    /// @param[in] dispatcher 控件绑定的调度器。
    /// @return 新建控件；未注册该类型时为空。
    Ref<Widget> create(TypeId type, Dispatcher& dispatcher) const;

    /// @brief 类型的诊断名称
    /// @param[in] type 元素类型标识。
    /// @return 名称；未注册该类型时为空。
    std::string_view nameOf(TypeId type) const;

    /// @brief 已注册的类型数量
    /// @return 条目数。
    std::size_t size() const noexcept { return entries_.size(); }

    /// @brief 清空注册表
    void clear();

private:
    /// @brief 一个已注册条目
    struct Entry {
        Factory factory; ///< 控件工厂。
        std::string name; ///< 诊断名称。
    };

    std::unordered_map<const void*, Entry> entries_; ///< 按类型指针索引的条目。
};

/// @brief 进程级注册表，控件在启动时注册自身（M3-S3.5）
/// @return 全局注册表的引用，在进程生命周期内有效。
WidgetFactoryRegistry& defaultWidgetRegistry();

} // namespace jewel::detail
