#pragma once

/// @file
/// @brief 锚定变量 `AnimatedValue`：动画直接写的一块控件存储，不经过属性表。
///
/// 动画的目标本来只需要"一块能写的地方"。`PropertyTarget<T>` 用两个回调表达这件事，
/// 而控件里大多数过渡值（状态蒙版强度、焦点环透明度……）根本没有属性键，也不该为了
/// 动画去属性表里占一格。`AnimatedValue<T>` 就是这块存储本身：控件把它声明成成员，
/// 动画按地址写入，写完回调宿主失效重绘。
///
/// 通道身份就是这块存储的地址，因此同一个锚定变量上的新动画照常替换旧动画，不同控件、
/// 不同锚定变量互不干扰。存储由 `std::shared_ptr` 持有、动画只拿弱引用：控件先销毁时
/// 动画的写入自动变成空操作，不存在悬垂指针。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <jewel/animation/channel.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 值能否比较相等：能就不用每次写入都通知宿主刷新。
/// @tparam T 值的类型。
template <class T>
concept EqualityComparable = requires(const T& lhs, const T& rhs) { lhs == rhs; };

/// @brief 锚定变量：动画直接写入的控件存储，写完通知宿主刷新。
///
/// @code{.cpp}
/// // 控件成员
/// anim::AnimatedValue<float> hover_ = animatedValue(0.0f);   // 控件基类帮你接好刷新
/// // 状态切换时
/// animate(anim::tween(hover_, 1.0f, 90ms));
/// // 绘制时
/// context.drawShape(surface, SolidBrush{overlay.withAlpha(0.08f * hover_.get())});
/// @endcode
///
/// @par 线程安全
/// 只在宿主线程读写；读取（`get()`）可以在渲染线程上发生，但需要宿主保证生命周期。
/// @par 生命周期
/// 拷贝被禁止（身份是地址）；移动只搬运同一块存储。变量销毁后，仍在播的动画其写入
/// 变成空操作。
/// @tparam T 值的类型。
template <class T>
class AnimatedValue {
public:
    /// @brief 值的类型。
    using value_type = T;
    /// @brief 值变化后的回调。
    using ChangeHandler = std::function<void()>;

    /// @brief 构造零值锚定变量。
    AnimatedValue() : slot_(std::make_shared<Slot>()) {}

    /// @brief 用初始值构造锚定变量。
    /// @param[in] initial 初始值。
    explicit AnimatedValue(T initial) : slot_(std::make_shared<Slot>()) {
        slot_->value = std::move(initial);
    }

    /// @brief 移动构造：两个句柄指向同一块存储。
    /// @param[in] other 源变量，移动后仍然有效并指向同一块存储。
    AnimatedValue(AnimatedValue&& other) noexcept = default;

    /// @brief 禁止复制：身份是存储地址，复制会让两个动画抢同一块存储的语义糊掉。
    AnimatedValue(const AnimatedValue&) = delete;

    /// @brief 移动赋值。
    /// @param[in] other 源变量。
    /// @return 自身引用。
    AnimatedValue& operator=(AnimatedValue&& other) noexcept = default;

    /// @brief 禁止复制赋值。
    AnimatedValue& operator=(const AnimatedValue&) = delete;

    /// @brief 析构；仍在播的动画随后写入为空操作。
    ~AnimatedValue() = default;

    /// @brief 绑定值变化回调。
    ///
    /// 控件一般交给基类的 `animatedValue()` 设置成"失效重绘"，不需要自己传。
    /// @param[in] handler 值真正变化时调用的函数。
    void onChanged(ChangeHandler handler) { slot_->onChanged = std::move(handler); }

    /// @brief 读取当前值。
    /// @return 值的常量引用；绘制路径直接用它。
    const T& get() const noexcept { return slot_->value; }

    /// @brief 立即设置取值（不走动画），并通知刷新。
    /// @param[in] value 新值；与当前值相同时不通知。
    /// @return 自身引用。
    AnimatedValue& set(const T& value) {
        write(value);
        return *this;
    }

    /// @brief 立即设置取值（不走动画），并通知刷新。
    /// @param[in] value 新值；与当前值相同时不通知。
    /// @return 自身引用。
    AnimatedValue& operator=(const T& value) { return set(value); }

    /// @brief 动画目标：读写这块存储，通道身份就是它自己。
    /// @return 目标；变量销毁后写入变成空操作。
    PropertyTarget<T> target() const {
        std::weak_ptr<Slot> weak = slot_;
        return PropertyTarget<T>(
            [weak]() -> T {
                const std::shared_ptr<Slot> slot = weak.lock();
                return slot != nullptr ? slot->value : T{};
            },
            [weak](const T& value) {
                if (const std::shared_ptr<Slot> slot = weak.lock(); slot != nullptr) {
                    writeTo(*slot, value);
                }
            },
            channel());
    }

    /// @brief 通道身份。
    /// @return 以这块存储的地址为准的通道身份。
    ChannelId channel() const noexcept {
        const void* identity = slot_.get();
        return ChannelId{identity, identity, 0};
    }

private:
    /// @brief 一块取值加一个刷新回调；被所有句柄共享。
    struct Slot {
        T value{};
        ChangeHandler onChanged;
    };

    static void writeTo(Slot& slot, const T& value) {
        if constexpr (EqualityComparable<T>) {
            if (slot.value == value) {
                return;
            }
        }
        slot.value = value;
        if (slot.onChanged) {
            slot.onChanged();
        }
    }

    void write(const T& value) { writeTo(*slot_, value); }

    std::shared_ptr<Slot> slot_;
};

/// @brief 从锚定变量的当前值动画到目标值。
/// @tparam T 值的类型。
/// @param[in] value 锚定变量。
/// @param[in] to 终点值。
/// @param[in] duration 时长。
/// @param[in] easing 缓动曲线；默认线性。
/// @return 动画。
template <class T>
Animation tween(const AnimatedValue<T>& value, T to, Duration duration, Easing easing = Easing{}) {
    return bind(Tween<T>{value.get(), std::move(to), duration, easing}, value.target());
}

/// @brief 从指定起点动画到目标值。
/// @tparam T 值的类型。
/// @param[in] value 锚定变量。
/// @param[in] from 起点值。
/// @param[in] to 终点值。
/// @param[in] duration 时长。
/// @param[in] easing 缓动曲线；默认线性。
/// @return 动画。
template <class T>
Animation tween(const AnimatedValue<T>& value, T from, T to, Duration duration,
                Easing easing = Easing{}) {
    return bind(Tween<T>{std::move(from), std::move(to), duration, easing}, value.target());
}

/// @brief 锚定变量上的关键帧动画。
///
/// 时长取最后一帧的时间；`stop()` 会写回第一帧的取值。
/// @tparam T 值的类型。
/// @param[in] value 锚定变量。
/// @param[in] frames 关键帧列表，构造时按时间稳定排序。
/// @param[in] easing 缓动曲线；默认线性。
/// @return 动画。
template <class T>
Animation keyframes(const AnimatedValue<T>& value, std::vector<Keyframe<T>> frames,
                    Easing easing = Easing{}) {
    return bind(Keyframes<T>{std::move(frames), easing}, value.target());
}

} // namespace jewel::anim
