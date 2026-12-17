# FrameClock：帧时间和瞬时帧率

[公开声明](../../../include/jewel/core/frame_clock.hpp) · [窗口与动画](../customization.md)

`jewel::FrameClock` 用 `std::chrono::steady_clock` 表示单调时间。它记录已经推进的帧，不会创建定时器、请求重绘或限制帧率。普通窗口由框架推进，单独创建时钟适合自建宿主、测试和诊断。

## 不等待真实时间，验证首帧与回退

```cpp
#include <jewel/core/frame_clock.hpp>
#include <cassert>
#include <chrono>

void checkFrameTiming() {
    using namespace std::chrono_literals;
    jewel::FrameClock clock;
    const jewel::FrameTimePoint start{};
    auto first = clock.tick(start);
    assert(first.frameIndex == 1 && first.delta == 0ms);
    auto second = clock.tick(start + 20ms);
    assert(second.delta == 20ms && clock.instantaneousFrameRate() == 50.0);
    auto outOfOrder = clock.tick(start + 15ms);
    assert(outOfOrder.delta == 0ms);
    auto next = clock.tick(start + 25ms);
    assert(next.delta == 10ms);
    clock.reset();
    assert(clock.frameIndex() == 0);
}
```

第三帧传入的时间早于第二帧。虽然负间隔会被夹为零，`presentationTime` 仍记录传入的 15 ms，所以第四帧从 15 ms 算起，而不是从 20 ms 算起。需要丢弃乱序采样时应在 `tick` 之前筛选。

| 方法 | 结果 |
| --- | --- |
| `FrameClock::now()` | `FrameTimePoint`，单调时间点，不用于显示日期 |
| `tick()`、`tick(time)` | 以当前或传入时间推进一帧，返回 `FrameTime`，包含序号、呈现时间、间隔 |
| `current()` | 最近一次整帧快照，不推进时钟。尚未推进时各字段为零值 |
| `frameIndex()` | `uint64_t`，初始为 0；每次调用 `tick` 加一，即使两次时间相同 |
| `instantaneousFrameRate()` | 最近一次正间隔秒数的倒数，首帧或非正间隔返回 0，不是滑动平均帧率 |
| `reset()` | 清除快照，下次 `tick` 重新产生序号 1、间隔 0 的首帧 |

成员调用线程安全。若要同时显示帧序号和耗时，读取一次 `current()`，使用同一快照中的字段。`FrameDuration::count()` 的单位取决于时钟，显示毫秒可用 `std::chrono::duration<double, std::milli>(frame.delta).count()`。
