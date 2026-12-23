# 主题、控件扩展与动画

[使用手册](README.md) · [样式](../../include/jewel/style) · [动画](../../include/jewel/animation)

## 从改动最小的入口开始

| 目标 | 选择 | 不需要做的事 |
| --- | --- | --- |
| 统一应用的明暗、颜色、密度 | `Application::setTheme` 或 `setThemeMode` | 不逐个重写控件颜色 |
| 使用设计包已有的外观 | 控件的 `variant` 或 `VariantProperty` | 不为每个变体创建子类 |
| 保留输入逻辑，替换视觉结构 | `ControlTemplate` | 不重写按压、焦点和禁用行为 |
| 跨控件复用输入逻辑 | `Behavior` | 不在行为里绘制视觉树 |
| 自定义测量、绘制和交互 | 派生 `Control`，参见[自定义控件](../../samples/custom_control/main.cpp) | 只组合现有控件时优先用 `Component` |

### 使用主题

```cpp
#include <jewel/ui/application.hpp>
#include <jewel/style/theme.hpp>

void useDarkTheme(jewel::Application& app) {
    auto theme = jewel::Theme::dark()
        .withAccent(jewel::Color::fromHex(0x73B7FF))
        .withDensity(1.0f);
    app.setTheme(theme);
}
```

[Theme](../../include/jewel/style/theme.hpp) 是不可变快照。`light()`、`dark()`、`highContrast()` 创建预设，`fromTokens` 从设计令牌构建；`withMode`、`withContrast`、`withMotionScale` 返回新快照，单独调用不会修改应用。切换后不要继续用旧快照计算新画面的颜色。

自绘时用 `color(role)`、`brush(role)` 或 `surfaceBrush(role)` 读取[颜色角色](../../include/jewel/style/color_role.hpp)，`cornerRadius(scale, shorterSide)` 解析与尺寸有关的圆角，`motion(token)` 获取动效规格。设计包提供的名称有适用范围，例如 MD3 按钮可通过 `Button::VariantProperty` 传入 `std::string("outlined")`，不能假设所有控件都支持这个名称。

## 模板与行为

1. 用 `Element::withPart("PART_Label")` 给模板树中的元素命名，名称须和宿主使用的部件名一致。
2. 用 [ControlTemplate](../../include/jewel/ui/templates/control_template.hpp) 的 `part<TextBlock>("PART_Label")` 声明类型，再用 `bind(Button::TextProperty, "PART_Label", TextBlock::TextProperty)` 将宿主文字送入标签。属性类型应一致。
3. 在创建页面前，通过 `app.templates().add(Button::typeTag(), "flat", value)` 注册。需要该模板的实例调用 `templateKey("flat")`。空键是类型默认项；只改一个实例用 `templateOverride`。完整部件和绑定见[按钮模板](../../samples/custom_button_template/main.cpp)。
4. [TemplateRegistry](../../include/jewel/ui/templates/template_registry.hpp) 持有模板副本，仅在 UI 线程修改。`find()` 返回的指针只在注册表下次变更前有效，不要长期缓存。

原型上的 `templateKey` 和 `templateOverride` 会随 `Element` 快照传递。重复协调同一份模板不会重建部件；用 `templateOverride(ControlTemplate{})` 清除覆盖后，重新按键和默认模板解析。

部件名在各自模板内唯一。嵌套模板把内容转交给 `PART_Content` 或 `PART_Items` 时，部件仍归声明它的外层模板。替换模板必须满足控件默认模板的必需部件和新模板自身的声明；可选部件可以省略，提供时类型必须匹配。缺少必需部件、类型错误或重名会记录警告并保留原来的树和绑定；首次挂载没有旧树时回退到控件默认模板。依赖内部部件的复合控件（例如 `Expander`）不能用普通容器代替这些部件。

[Behavior](../../include/jewel/ui/behaviors/behavior.hpp) 在 `onAttached` 建立关联，在 `onDetached` 清理。`onPointerEvent`、`onKeyEvent`、`onTextInput`、`onFocusChanged` 同步接收事件。声明式控件用 `Button() | behavior<MyBehavior>(...)`，[由协调器管理实例](ui/Control.md#声明行为与手动附加)。手动附加时用 `control.attach<MyBehavior>(...)` 取得并保存 [BehaviorHandle](../../include/jewel/ui/behaviors/behavior_handle.hpp)；临时句柄析构会立即分离。提前移除可 `control.detach(std::move(handle))`。只有需要接管默认逻辑时才考虑 `suppressDefault()`。

多状态交互可使用 [StateMachine](../../include/jewel/ui/state_machine.hpp)：通过构建器声明状态、转换和守卫，`send(signal)` 提交信号，`currentState()` 查看当前状态。处理发生在发送线程；转换要触碰控件时从 UI 线程发送。参见[状态机示例](../../samples/state_machine/main.cpp)。

## 启动并控制动画

```cpp
#include <jewel/jewel.hpp>

jewel::anim::AnimationHandle fadeIn(jewel::Window& window, jewel::Widget& target) {
    using namespace std::chrono_literals;
    return window.animationScheduler()->start(
        jewel::anim::tween(target[jewel::Widget::OpacityProperty],
                           0.0f, 1.0f, 300ms, jewel::anim::OutCubic));
}
```

窗口调度器跟随窗口帧推进，传入同窗目标。上例显式从 0 开始；如果中途改变方向又不想跳回 0，用 `tween(target[Widget::OpacityProperty], endValue, duration)` 从当前值过渡。需要精确控制测试时间时，单独创建 [AnimationScheduler](../../include/jewel/animation/scheduler.hpp)，手动 `advance(delta)`；不要再手动推进窗口的调度器。

| 需求 | API 与语义 |
| --- | --- |
| 两端插值 | [tween](../../include/jewel/animation/tween.hpp) 配合缓动曲线；非连续值如 `bool` 使用阶跃 |
| 明确中间状态 | [keyframes](../../include/jewel/animation/keyframes.hpp) 定义多个采样点；渐变可通过 `brushTarget(...).stopOffset(i)` 指定已有停靠点 |
| 多段组合 | [parallel](../../include/jewel/animation/group.hpp) 同时开始，串行组依次衔接，错峰组按间隔延迟各项 |
| 内部绘制变量 | [AnimatedValue](../../include/jewel/animation/animated_value.hpp) 的 `onChanged` 请求重绘；目标销毁后动画写入不再生效 |
| 延迟播放 | [AnimationOptions](../../include/jewel/animation/options.hpp) 默认自动开始、正向、一次、速率 1；`autoStart = false` 后用 `play()`，速率 0 冻结，负值反向 |

同一个属性通道上启动新动画会替换旧播放，旧句柄收到 `StopReason::Replaced`。多个效果需要共存时应选不同通道，例如同时改变透明度和渐变停靠点。参见[组合与替换示例](../../samples/animation_showcase/main.cpp)。

### 结束还是打断

[AnimationHandle](../../include/jewel/animation/animation_handle.hpp) 的 `pause()` / `resume()` 保留当前位置；`seek(position)` 跳转，`reverse()` 原地反向。结束方式直接决定下一帧显示什么：

- `stop()` 回到起点，适合重置。
- `cancel()` 保留当前值，适合手势接管或中途改目标。
- `finish()` 跳到终点并触发完成回调，适合跳过过渡。

`isFinished()` 也可能表示播放被停止。业务逻辑只关心到达终点时用 `onCompleted`，需要区分打断原因时用 `onStopped`。回调可能晚于原页面的使用期，避免捕获无生命周期保证的控件裸指针。
