#pragma once

/// @file
/// @brief 控件模板注册表 `TemplateRegistry`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/type_id.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace jewel {

namespace detail {
/// @brief 读取模板注册项及其修订号的内部访问器。
class TemplateAccess;
}

/// @brief 把“控件类型 + 模板键”映射到控件实例化的模板（设计 05 §7.5）。
///
/// 单个控件的解析顺序为：
/// `templateOverride()` → `templateKey()` 对应的注册表项 → 空键（类型默认）
/// 对应的注册表项 → `Control::buildDefaultTemplate()`。空键表示该控件的默认
/// 模板，因此设计语言把标准外观注册到空键，应用无需改代码即可替换某一控件
/// 类型的外观。
///
/// @par 线程安全
/// 仅限 UI 线程；变更后 `revision()` 递增。
/// @par 生命周期
/// 注册表拥有模板副本；`find()` 返回的指针在下次变更前有效。
class JEWEL_API TemplateRegistry {
public:
    /// @brief 注册模板。
    /// @param[in] control 控件类型。
    /// @param[in] key 模板键；空键表示默认模板。
    /// @param[in] value 模板；已有项会被替换。
    void add(TypeId control, std::string_view key, ControlTemplate value);

    /// @brief 查找模板。
    /// @param[in] control 控件类型。
    /// @param[in] key 模板键。
    /// @return 模板指针；未找到时为空，指针在下次变更前有效。
    const ControlTemplate* find(TypeId control, std::string_view key) const;

    /// @brief 判断是否存在匹配模板。
    /// @param[in] control 控件类型。
    /// @param[in] key 模板键。
    /// @return 存在时为 `true`。
    bool contains(TypeId control, std::string_view key) const;

    /// @brief 移除一个模板。
    /// @param[in] control 控件类型。
    /// @param[in] key 模板键。
    /// @return 确实移除时为 `true`。
    bool remove(TypeId control, std::string_view key);

    /// @brief 已注册模板数量。
    /// @return 条目数。
    std::size_t size() const noexcept { return entries_.size(); }

    /// @brief 注册表版本号。
    ///
    /// 每次变更递增。控件在下次协调时重新查找，仅命中的注册项变化时重建模板。
    /// @return 单调递增的版本号。
    std::uint64_t revision() const noexcept { return revision_; }

    /// @brief 清空全部模板。
    void clear();

private:
    friend class detail::TemplateAccess;

    struct Entry {
        TypeId control;
        std::string key;
        ControlTemplate value;
        std::uint64_t revision;
    };

    const Entry* findEntry(TypeId control, std::string_view key) const;

    std::vector<Entry> entries_;
    std::uint64_t revision_ = 0;
};

/// @brief 进程级模板注册表。
///
/// `Application::templates()` 返回同一实例，协调器在实例化控件模板时读取它。
/// @return 默认注册表引用。
TemplateRegistry& defaultTemplateRegistry();

} // namespace jewel
