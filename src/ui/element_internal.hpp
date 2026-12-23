#pragma once

/// @file
/// @brief 元素声明式数据与类型擦除访问入口的内部接口。
///
/// 公开头文件只前向声明这些类型；控件与协调器包含本文件来构造元素，而不把
/// 控件内部结构暴露进公开 API。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/element.hpp>

#include <array>
#include <bit>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <jewel/ui/property_descriptor.hpp>
#include <jewel/ui/type_id.hpp>
#include <jewel/ui/widget.hpp>

namespace jewel {
/// @brief 已核对默认命令载荷的按钮。
class Button;
/// @brief 已核对范围属性写入次序的滑块。
class Slider;
}

/// @brief 元素数据、载荷与访问入口的内部实现细节
namespace jewel::detail {

/// @brief 控件专用的声明式载荷基类
///
/// 控件派生它来承载属性表无法表达的状态（M3-S3.5）；公开头文件只看到
/// 前向声明，因此具体布局不进入公开 ABI。
struct ElementPayload {
    /// @brief 销毁载荷
    /// @par 生命周期
    /// 由 `std::shared_ptr<const ElementPayload>` 共享持有，元素复制不复制载荷。
    virtual ~ElementPayload() = default;
};

/// @brief 先恢复构建器回调，再应用管道中按事件去重的覆盖。
struct EventPayload final : ElementPayload {
    /// @brief 构建器快照与管道事件共用同一不可变载荷身份。
    /// @param[in] original 控件原有载荷。
    /// @param[in] key 事件标识，空标识保留给构建器回调。
    /// @param[in] install 安装回调的函数。
    EventPayload(std::shared_ptr<const ElementPayload> original, TypeId key, std::function<void(Widget&)> install)
        : base(std::move(original)) {
        handlers.emplace_back(key, std::move(install));
    }

    std::shared_ptr<const ElementPayload> base; ///< 原控件专用载荷。
    std::vector<std::pair<TypeId, std::function<void(Widget&)>>> handlers; ///< 按首次声明顺序安装。
};

/// @brief 构造与协调属性表共用的临时索引。下标加一存储，始终预留一个空槽。
class PropertySlots {
public:
    static constexpr std::size_t capacity = 255;

    /// @brief 查找键对应的槽位，碰撞时线性探测。
    /// @param[in] entries 下标所指向的属性表，最多 255 项。
    /// @param[in] key 待查找的键。
    /// @return 槽位引用，零表示尚未登记。
    std::uint8_t& slot(std::span<const PropertyEntry> entries, const PropertyDescriptorBase* key) {
        return slots_[probe(entries, key)];
    }

    /// @brief 查询已冻结的索引，未命中时返回零。
    /// @param[in] entries 创建索引时使用的属性表。
    /// @param[in] key 待查找的键。
    /// @return 从一开始的属性序号。
    std::uint8_t find(std::span<const PropertyEntry> entries, const PropertyDescriptorBase* key) const {
        return slots_[probe(entries, key)];
    }

private:
    std::uint8_t probe(std::span<const PropertyEntry> entries, const PropertyDescriptorBase* key) const {
        const auto address = reinterpret_cast<std::uintptr_t>(key) / alignof(PropertyDescriptorBase);
        auto index = static_cast<std::uint8_t>(address ^ (address >> 8));
        while (slots_[index] && entries[slots_[index] - 1].key != key) {
            ++index;
        }
        return index;
    }

    std::array<std::uint8_t, capacity + 1> slots_{};
};

/// @brief 只读默认声明与属性索引。
struct PropertyDefaults;

/// @brief 实例声明的属性值，不持有子树、命令或事件载荷。
struct PropertyTable {
    std::vector<PropertyEntry> entries;
    const PropertyDefaults* defaults = nullptr; ///< 仅引用按类型静态存储的元数据。
    std::uint64_t overrides = 0; ///< 置位项按默认槽位升序紧排在附加项之前。

    /// @brief 获取包含默认项的逻辑长度。
    /// @return 默认项与额外声明的总数。
    std::size_t size() const noexcept;

    /// @brief 获取指定位置的有效声明，不复制值。
    /// @param[in] index 小于逻辑长度的位置。
    /// @return 覆盖值、默认值或附加值。
    const PropertyEntry& operator[](std::size_t index) const noexcept;
};

/// @brief 元素持有的不可变声明式数据
///
/// 由 `ElementAccess` 创建后不再修改，多个 `Element` 句柄可以共享同一份数据。
struct ElementData {
    /// @brief 挂载工厂：由调度器造一个同类型的空控件。
    ///
    /// 元素自己带着"怎么再建一个"，协调器因此不必查全局注册表——一张"所有控件"的表会
    /// 让每个控件都变成链接期可达，链接器就裁不掉没用到的那些。
    using Factory = Widget::InstanceFactory;

    TypeId type; ///< 元素类型标识。
    Factory factory{}; ///< 挂载工厂；`create` 为空表示只能靠注册表。
    std::string key; ///< 协调键，空表示无键。
    /// @brief 该元素在控件模板中对应的部件名，空表示不命名
    std::string part;
    std::uint64_t version = 0; ///< 元素版本号，默认 0。
    std::vector<Element> children; ///< 子元素，按声明顺序。
    std::shared_ptr<const ElementPayload> payload; ///< 声明式载荷，空表示无载荷。
    /// @brief 属性表，按声明顺序（设计 05 §3.4）
    std::shared_ptr<const PropertyTable> properties;
    /// @brief 用户操作该元素时要求控件执行的命令
    ///
    /// 共享持有，使元素复制保持廉价。
    std::shared_ptr<const Command> command;
    bool ownsChildTree = false; ///< 控件自行管理的子树不接受外部 Children 替换。
};

/// @brief 元素数据的类型擦除访问入口
///
/// `Element` 在公开头文件中只持有不透明指针，本类把这层数据开放给控件与
/// 协调器。
/// @par 线程安全
/// 只读访问线程安全：`ElementData` 创建后不可变。
/// @par 生命周期
/// 返回的指针与视图只在 `element` 或其副本存活期间有效。
class ElementAccess {
public:
    /// @brief 取得元素的内部数据
    /// @param[in] element 目标元素。
    /// @return 数据指针；空元素返回 `nullptr`。
    static const ElementData* get(const Element& element) noexcept { return element.data_.get(); }

    /// @brief 元素的声明式载荷
    /// @param[in] element 目标元素。
    /// @return 载荷；未携带或元素为空时返回 `nullptr`。
    static std::shared_ptr<const ElementPayload> payload(const Element& element) noexcept {
        return element.data_ != nullptr ? element.data_->payload : nullptr;
    }

    /// @brief 元素的挂载工厂
    /// @param[in] element 目标元素。
    /// @return 工厂；`create` 为空时只能靠注册表。
    static ElementData::Factory factory(const Element& element) noexcept {
        return element.data_ != nullptr ? element.data_->factory : ElementData::Factory{};
    }

    /// @brief 元素的模板部件名
    /// @param[in] element 目标元素。
    /// @return 部件名；未命名或元素为空时为空。
    static std::string_view part(const Element& element) noexcept {
        if (element.data_ == nullptr) {
            return {};
        }
        return element.data_->part;
    }

    /// @brief 元素实际存储的声明，不展开共享默认项。
    /// @param[in] element 目标元素。
    /// @return 属性视图，按声明顺序；空元素返回空视图。
    static std::span<const PropertyEntry> properties(const Element& element) noexcept {
        if (element.data_ == nullptr || !element.data_->properties) {
            return {};
        }
        return element.data_->properties->entries;
    }

    /// @brief 用已有数据构造元素句柄
    /// @param[in] data 元素数据，所有权转交返回的元素。
    /// @return 引用 `data` 的元素；`data` 为空时返回空元素。
    static Element adopt(std::shared_ptr<const ElementData> data) {
        Element element;
        element.data_ = std::move(data);
        return element;
    }

    /// @brief 构造待冻结的元素元数据。
    /// @param[in] type 元素类型标识。
    /// @param[in] key 协调键。
    /// @param[in] version 元素版本号。
    /// @param[in] children 子元素。
    /// @param[in] payload 声明式载荷。
    /// @param[in] factory 挂载工厂。
    /// @return 尚未对外发布的元素数据。
    static std::shared_ptr<ElementData> makeData(TypeId type, std::string key, std::uint64_t version,
                                                 std::vector<Element> children,
                                                 std::shared_ptr<const ElementPayload> payload,
                                                 ElementData::Factory factory) {
        auto data = std::make_shared<ElementData>();
        data->type = type;
        data->factory = factory;
        data->key = std::move(key);
        data->version = version;
        data->children = std::move(children);
        data->payload = std::move(payload);
        return data;
    }

    /// @brief 用各部分构造元素
    /// @param[in] type 元素类型标识。
    /// @param[in] key 协调键，空表示无键。
    /// @param[in] version 元素版本号。
    /// @param[in] children 子元素。
    /// @param[in] payload 声明式载荷；空表示无载荷。
    /// @param[in] properties 初始属性表。
    /// @param[in] factory 挂载工厂；空表示只能靠注册表。
    /// @return 新建的元素。
    static Element make(TypeId type,
                        std::string key,
                        std::uint64_t version,
                        std::vector<Element> children,
                        std::shared_ptr<const ElementPayload> payload,
                        std::vector<PropertyEntry> properties = {},
                        ElementData::Factory factory = {}) {
        auto data = makeData(type, std::move(key), version, std::move(children), std::move(payload), factory);
        if (!properties.empty()) {
            data->properties = freezeProperties(std::move(properties));
        }
        return adopt(std::move(data));
    }

    /// @brief 冻结属性表，每个描述符只保留最后一个有效声明。
    /// @param[in] entries 待冻结的属性条目。
    /// @param[in,out] changes 管道覆盖项；冻结时转移所有权。
    /// @param[in] defaults 可选的静态控件默认元数据。
    /// @return 共享的不可变属性表。
    static std::shared_ptr<const PropertyTable>
    freezeProperties(std::vector<PropertyEntry> entries, std::span<PropertyEntry> changes = {},
                     const PropertyDefaults* defaults = nullptr);
};

/// @brief 默认值与声明次序来自独立的空构建器，不采样用户实例。
struct PropertyDefaults {
    Element prototype;
    PropertySlots positions;
    std::uint64_t replay = 0; ///< 自比较也不相等的默认项仍须重放。

    /// @brief 仅为已核对默认构造语义的类型创建一次元数据。
    /// @tparam T 不依赖实例环境的控件类型。
    /// @return 同一类型共享的只读默认声明。
    template <class T>
        requires (std::is_same_v<T, Button> || std::is_same_v<T, Slider>)
    static const PropertyDefaults& forType() {
        static const PropertyDefaults defaults = [] {
            PropertyDefaults result{T{}, {}};
            const auto entries = ElementAccess::properties(result.prototype);
            const auto& data = *ElementAccess::get(result.prototype);
            if (entries.empty() || entries.size() > 64 || data.ownsChildTree || !data.children.empty() ||
                !data.factory.create || data.type != T::typeTag() || !data.key.empty() || data.command) {
                throw LogicError("Invalid control default declaration");
            }
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].isBinding()) {
                    throw LogicError("Control defaults cannot contain bindings");
                }
                result.positions.slot(entries, entries[i].key) = static_cast<std::uint8_t>(i + 1);
                const auto& entry = entries[i];
                if (!entry.key->equals(entry.value.get(), entry.value.get())) {
                    result.replay |= std::uint64_t{1} << i;
                }
            }
            return result;
        }();
        return defaults;
    }

    /// @brief 复用空声明的工厂与回调，仅复制后续显式覆盖。
    /// @tparam T 已核对默认语义的控件类型。
    /// @return 可通过现有管道派生的不可变起点。
    template <class T>
    static const Element& seed() {
        static const Element base = [] {
            const auto& defaults = forType<T>();
            auto data = std::make_shared<ElementData>(*ElementAccess::get(defaults.prototype));
            data->properties = ElementAccess::freezeProperties({}, {}, &defaults);
            return ElementAccess::adopt(std::move(data));
        }();
        return base;
    }
};

inline std::size_t PropertyTable::size() const noexcept {
    if (!defaults) {
        return entries.size();
    }
    return ElementAccess::properties(defaults->prototype).size() + entries.size() - std::popcount(overrides);
}

inline const PropertyEntry& PropertyTable::operator[](std::size_t index) const noexcept {
    if (!defaults) {
        return entries[index];
    }
    const auto base = ElementAccess::properties(defaults->prototype);
    if (index >= base.size()) {
        return entries[index - base.size() + std::popcount(overrides)];
    }
    const auto bit = std::uint64_t{1} << index;
    return overrides & bit ? entries[std::popcount(overrides & (bit - 1))] : base[index];
}

} // namespace jewel::detail
