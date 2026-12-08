#pragma once

/// @file
/// @brief 类型安全的动画目标 `PropertyTarget<T>`，以及把时间函数绑到目标上的入口。
///
/// 目标只暴露"读当前值"与"写新值"两件事，因此动画模块不需要知道控件、属性键或
/// 通知机制；控件层用一行把属性键包成目标，动画模块不必反过来依赖 UI。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include <jewel/animation/channel.hpp>
#include <jewel/animation/group.hpp>
#include <jewel/animation/keyframes.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 一个可动画的属性通道：读当前值、写新值，外加通道身份。
///
/// 空目标（默认构造）的读写都是 no-op，因此"没有目标"不会让动画崩溃，只会什么也不做。
/// 目标本身不持有控件，只持有两个回调；控件销毁后目标必须一并丢弃。
///
/// @par 线程安全
/// 值类型；读写回调在调用方线程上执行，动画采样因此仍是"在哪采样就在哪写"。
/// @tparam T 属性的值类型。
template <class T>
class PropertyTarget {
public:
    /// @brief 目标的值类型。
    using value_type = T;
    /// @brief 读取当前值的回调。
    using Reader = std::function<T()>;
    /// @brief 写入新值的回调。
    using Writer = std::function<void(const T&)>;

    /// @brief 构造空目标：读写都是 no-op。
    PropertyTarget() noexcept = default;

    /// @brief 用读写回调与通道身份构造目标。
    /// @param read 读取当前值；为空时 `current()` 返回空值。
    /// @param write 写入新值；为空时 `write()` 什么也不做。
    /// @param channel 通道身份；空表示这个目标不参与替换。
    PropertyTarget(Reader read, Writer write, ChannelId channel = {})
        : read_(std::move(read)), write_(std::move(write)), channel_(channel) {}

    /// @brief 通道身份。
    /// @return 构造时给出的身份。
    const ChannelId& channel() const noexcept { return channel_; }

    /// @brief 是否可写。
    /// @return 写入回调非空时为 `true`。
    bool isValid() const noexcept { return static_cast<bool>(write_); }

    /// @brief 读取当前值。
    /// @return 当前值；空目标返回 `T{}`。
    T current() const { return read_ ? read_() : T{}; }

    /// @brief 写入新值。
    /// @param value 新值；空目标忽略。
    void write(const T& value) const {
        if (write_) {
            write_(value);
        }
    }

    /// @brief 派生一个子通道。
    ///
    /// 读：先读整个属性，再用 `get` 取出子值；写：读回当前属性、用 `patch` 打补丁、
    /// 整体写回。因此多个子通道可以同时动画，各自的写入不会互相覆盖。
    /// @tparam U 子通道的值类型。
    /// @param index 子通道序号，用于让不同子通道拥有不同的通道身份。
    /// @param get 从整个属性取出子值。
    /// @param patch 把子值写回整个属性。
    /// @return 子通道目标；父目标为空时子目标同样为空。
    template <class U>
    PropertyTarget<U> sub(std::uint32_t index, std::function<U(const T&)> get,
                          std::function<void(T&, const U&)> patch) const {
        ChannelId child = channel_;
        child.sub = index;
        Reader reader = read_;
        Writer writer = write_;
        return PropertyTarget<U>(
            [reader, get]() -> U { return reader ? get(reader()) : U{}; },
            [reader, writer, get, patch](const U& value) {
                if (!reader || !writer) {
                    return;
                }
                T base = reader();
                patch(base, value);
                writer(base);
            },
            child);
    }

private:
    Reader read_;
    Writer write_;
    ChannelId channel_{};
};

/// @brief 把一个值动画（`Tween`/`Keyframes`）绑到属性目标上。
///
/// 这是"值动画"与"绑定"之间唯一的一步：动画本身只描述"进度 → 值"，绑定负责把值写进
/// 目标、记住起始值用于 `stop()` 回退，并把通道身份交给调度器做替换。同一个值动画可以
/// 绑到不同目标（各得一份 `Animation`），也可以只当值函数采样、完全不绑。
/// @tparam Track 值动画类型，需提供 `value_type`、`timeline()`、`valueAt()`。
/// @param track 值动画。
/// @param target 目标通道；为空时动画仍然存在，但不产生写入。
/// @return 已绑定的动画。
template <class Track>
Animation bind(Track track, PropertyTarget<typename Track::value_type> target) {
    using value_type = typename Track::value_type;
    const value_type base = track.valueAt(0.0f);
    const PropertyTarget<value_type> sink = target;
    return animate(
        track, [sink](const value_type& value) { sink.write(value); },
        [sink, base]() { sink.write(base); }, sink.channel());
}

/// @brief 从当前值动画到目标值。
///
/// 起点是**创建动画时**读到的值；`stop()` 会写回这个值。
/// @tparam T 属性值类型。
/// @param target 目标通道。
/// @param to 终点值。
/// @param duration 时长。
/// @param easing 缓动曲线；默认线性。
/// @return 动画。
template <class T>
Animation tween(PropertyTarget<T> target, T to, Duration duration, Easing easing = Easing{}) {
    const T base = target.current();
    return bind(Tween<T>{base, std::move(to), duration, easing}, std::move(target));
}

/// @brief 从指定起点动画到目标值。
/// @tparam T 属性值类型。
/// @param target 目标通道。
/// @param from 起点值。
/// @param to 终点值。
/// @param duration 时长。
/// @param easing 缓动曲线；默认线性。
/// @return 动画。
template <class T>
Animation tween(PropertyTarget<T> target, T from, T to, Duration duration,
                Easing easing = Easing{}) {
    return bind(Tween<T>{std::move(from), std::move(to), duration, easing}, std::move(target));
}

/// @brief 关键帧动画。
///
/// 时长取最后一帧的时间；`stop()` 会写回第一帧的取值。
/// @tparam T 属性值类型。
/// @param target 目标通道。
/// @param frames 关键帧列表，构造时按时间稳定排序。
/// @param easing 缓动曲线；默认线性。
/// @return 动画。
template <class T>
Animation keyframes(PropertyTarget<T> target, std::vector<Keyframe<T>> frames,
                    Easing easing = Easing{}) {
    return bind(Keyframes<T>{std::move(frames), easing}, std::move(target));
}

} // namespace jewel::anim
