# Widget：从声明到运行时节点

[DispatcherObject](../core/DispatcherObject.md) → `Widget` · [公开声明](../../../include/jewel/ui/widget.hpp) · [控件测试](../../../tests/unit/ui/widget_tests.cpp)

`jewel::Widget` 是保留式界面树中的节点，提供布局、绘制、命中测试和属性系统。需要键盘焦点、可用状态或设计包外观时使用 [Control](Control.md)，只需要组合现有控件时优先使用 [Component](Component.md)。

## 三种状态不要混用

| 问题 | API | 说明 |
| --- | --- | --- |
| 对象有没有所属线程 | `isAttached()`、`dispatcher()` | 显式传入 `Dispatcher&` 构造的实例已有线程归属。分离构建器不能访问 `dispatcher()` |
| 是否已经在已加载树中 | `isLoaded()`、`rootWindow()` | 构造对象、加入独立面板和挂载到窗口是不同阶段。独立树可以布局而没有窗口；模板部件与虚拟行后代跟随所在子树进出窗口 |
| 是否参与本轮显示 | `visibility()`、`isVisible()`、`participatesInLayout()` | 本节点的可见性不保证所有祖先都可见，更不代表原生窗口正在显示 |

`children({...})` 和 `children(std::vector<Element>)` 设置**声明**，`declaredChildren()` 读取这些描述。无参 `children()` 读取已经建立父子关系的 `Ref<Widget>` 列表。两者不能互换。`parent()` 是借用指针；`children()` 是借用视图，修改树前先复制需要保留的句柄。

转换为 `Element` 时只快照声明内容，不复制模板骨架、组件构建结果、虚拟化行或复合控件的内部编辑器等运行时节点。已应用模板的控件从 `PART_Items`（优先）或 `PART_Content` 读取内容。

## 可见、透明和可点击

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/widget.hpp>
#include <cassert>

void checkVisibility() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Widget> w(new Widget(ui));
    w->visibility(Visibility::Hidden);
    assert(!w->isVisible() && w->participatesInLayout());
    w->visible(false);
    assert(!w->participatesInLayout());
    w->visible(true).opacity(-0.2f).hitTestVisible(false);
    assert(w->isVisible() && w->opacity() == 0.0f && !w->hitTestVisible());
}
```

`visible(false)` 是 `Collapsed` 的简写，不是 `Hidden`。需要保留布局位置时显式使用 `Hidden`。`opacity` 被限制到 0～1，`blur` 的负半径按 0 处理。透明度只控制画面；让装饰层的整个子树对指针透明应使用 `hitTestVisible(false)`。

## 尺寸和坐标

| 读取 | 原点与单位 | 什么时候使用 |
| --- | --- | --- |
| `measuredAvailableSize()` | 父级提供的约束，扣除外边距之前，DIP | 判断为何触发重新测量 |
| `desiredSize()` | 含内边距、不含外边距的期望尺寸 | 比较内容请求与实际分配 |
| `layoutBounds()` | 父节点坐标 | 诊断父容器如何排列子项 |
| `localBounds()` | 本地原点，宽高取排列结果 | 自绘、局部裁剪与命中 |
| `boundsInRoot()` | 累加布局偏移的根坐标 | 普通浮层定位，不含渲染变换，不是桌面屏幕坐标 |
| `dpiScale()` | 每 DIP 的设备像素数 | 文本或图像分辨率选择；不再缩放 DIP 位置 |

`transform` 和 `transformOrigin` 改变呈现而非布局请求。`clipToBounds` 按边界裁剪，`clip(shape)` 设置局部形状裁剪，`hitTestShape(shape)` 设置独立命中形状。使用 `hitTest(localPoint, options)` 时先把查询点放在调用节点的局部空间。检查 `result.target`，再读 `localPoint`、`inside` 和 `part`。`tolerance` 使用 DIP，`includeInvisible` 仅用于调试。

## 附加属性

用 `setProperty` / `getProperty` 写入或读取[附加键](./PropertyDescriptor.md)。`hasAttached` 判断是否显式设置，`clearAttached` 移除值并通知观察者重新读取默认值。例如 `Badge::AttachedTextProperty` 显式设为空字符串显示圆点，清除后不显示徽标。

## 前景装饰

`DecorationProperty<T>` 是固定使用绘制失效的附加键。用静态键和无状态函数给已有控件叠加视觉内容，不需要派生控件或安装行为。

```cpp
void drawMark(jewel::PaintContext& context, const jewel::Widget&,
              const jewel::Brush& brush) {
    context.drawShape(jewel::rectShape(jewel::Rect{0, 0, 6, 6}), brush);
}
inline const jewel::DecorationProperty<jewel::Brush> MarkProperty{"Editor.Mark", {}, drawMark};
```

用 `element.withProperty(MarkProperty, brush)`、`element.withBinding(MarkProperty, source)` 或 `widget.setProperty(MarkProperty, brush)` 附加，`widget.clearAttached(MarkProperty)` 移除。只有显式设置才绘制，包括显式设置默认值。装饰在子控件和控件自身前景之后按首次附加顺序绘制；改值不换位，移除再添加排到最后。

绘制函数使用锚点本地坐标，受锚点裁剪、透明度和变换约束，不改变布局或命中区域。它只在显示列表重录时运行，不是逐帧回调。不要在函数内调用 `finish()` 或修改控件树。

## 自定义控件何时请求刷新

| 方法 | 典型变化 | 影响 |
| --- | --- | --- |
| `invalidateMeasure()` | 字体、内容、边距、期望尺寸变化 | 标记自身测量、排列、绘制，并让祖先重新测量 |
| `invalidateArrange()` | 尺寸不变，子项摆放改变 | 标记排列和绘制，向祖先传播排列请求 |
| `invalidatePaint()` | 图案或颜色改变 | 重新录制自身绘制内容，不要求重新测量 |
| `invalidateVisual()` | 合成属性变化 | 更新合成版本，不强制重新录制显示列表 |

各自的 `measureVersion()`、`arrangeVersion()`、`paintVersion()`、`visualVersion()` 反映失效请求，不是帧号。`measureCount()` 才表示实际进入测量的次数。`ownDisplayList()` 只含本节点的绘制，子节点随后绘制。标准属性已有对应失效逻辑，不要在每次 setter 后再手动调用一次。

改变光标、命中区域、命中可见性、`key` 或 `tag` 只更新属性版本，不主动请求绘制。自定义控件若将这些值用于绘制，应显式调用 `invalidatePaint()`。切换主题会让继承该主题的控件重新测量并重新录制绘制内容，即使控件大小不变。设置了独立主题的子树不受影响。

`theme()` 优先读本节点覆盖，再读最近祖先的覆盖。`cursor(CursorShape::Default)` 表示继承，`effectiveCursor()` 查询最终形状。`key()` 用于协调，`tag()` 是业务附加数据，`zIndex()` 处理叠放；三者不应互相替代。菜单通过 `flyout` 或 `contextMenu` 配置，具体显示条件见 [Window](Window.md)；`flyoutPlacement()` 选择点击浮层相对控件的首选方向（默认 `Below`）。
