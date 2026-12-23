# PropertyDescriptor\<T\>：控件属性的读写与通知

[公开声明](../../../include/jewel/ui/property_descriptor.hpp) · [Widget](Widget.md) · [模型绑定](../core/Binding.md)

`Property<T>` 保存模型数据，`PropertyDescriptor<T>` 标识控件上如何读写一个值。键不保存某个控件的当前值。同一个 `Widget::OpacityProperty` 可以用于不同控件，各自拥有独立的不透明度。

## 从旧版属性键迁移

公开头文件从 `property_key.hpp` 改为 `property_descriptor.hpp`。`PropertyKeyBase`、`PropertyKey<T>` 和 `DecorationKey<T>` 分别改为 `PropertyDescriptorBase`、`PropertyDescriptor<T>` 和 `DecorationProperty<T>`；`AttachedProperty<T>` 不变。旧名称不提供别名，使用方需更新引用并重新编译。

静态描述符只替换末尾的 `Key`，例如 `Button::TextKey` → `Button::TextProperty`、`Control::TemplateKeyKey` → `Control::TemplateKeyProperty`。诊断名 `Control.TemplateKey`、元素协调键和模板查找键不变。

## 比较四条写入路径

| 入口 | 作用对象 | 通知行为 |
| --- | --- | --- |
| `element.withProperty(key, value)` | 返回新的声明 | 不直接修改已存在的实例，等协调时应用 |
| `widget.setProperty(key, value)` | 现有实例 | 键报告变化时触发属性观察者，返回 `Widget&` |
| `widget.bindProperty(key, binding)` | 实例与模型 | 先读取并写入，再订阅；绑定可写时也观察控件侧变化 |
| `widget[key]` 或 `propertyTarget(key)` | 动画目标 | 动画写入仍会失效，但绕过属性观察通知，避免逐帧写回模型 |

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/widget.hpp>
#include <cassert>

void checkPropertyDescriptor() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Widget> tile(new Widget(ui));
    int notifications = 0;
    auto watch = tile->observeProperty(Widget::OpacityProperty,
        [&](float value) { ++notifications; assert(value == 0.5f); });
    const auto measure = tile->measureVersion();
    tile->setProperty(Widget::OpacityProperty, 0.5f);
    tile->opacity(0.5f);
    assert(tile->getProperty(Widget::OpacityProperty) == 0.5f);
    assert(notifications == 1 && tile->measureVersion() == measure);
    watch.unsubscribe();
    tile->opacity(1.0f);
    assert(notifications == 1);
}
```

`observeProperty` 返回 [Subscription](../core/Subscription.md)，不是永久事件登记。观察者接收当前值，不需要从事件指针强制转换类型。对于模板参数推导，`0.5f` 是 `float`，`0.5` 则是 `double`；`PropertyDescriptor<std::string>` 要传 `std::string` 而非字符串数组。

## 键的元数据与使用边界

`name()` 供诊断，`valueType()` 表示值的类型，不代表宿主控件类型。必须在声明该键的类型或兼容派生类上使用，不能因为两个键都是字符串类型就交换宿主。`invalidation()` 描述影响范围：`None`、`Visual`、`Paint`、`Measure`。排列失效另有 `Widget::invalidateArrange()`，不是这里的第五个枚举值。

失效由键的写入函数执行，框架不会根据 `invalidation()` 再执行一遍。对于同时影响尺寸和显示列表的内容（如按钮文字），一次变更同时推进测量和绘制版本，只向祖先传播一次。即使排列尺寸不变，下一帧也会重新录制。需要规范化或联动其他状态的属性仍由专用写入函数处理。

`read(widget)` 返回值副本，`write(widget, value)` 返回应用器的变化标记。应用代码优先用控件 setter 或 `setProperty`，避免跳过通知。`PropertyEntry` 和无类型的 `apply`、`applyBinding`、`equals` 供属性表装配使用，不要把任意地址传给它们。动画目标和观察登记会使用键的地址，使用框架提供的静态键，不要保存指向临时键的引用。

## 为任意控件定义附加属性

包含 `jewel/ui/widget.hpp`，为键提供静态存储期。身份由键对象决定，不按名字查找。

```cpp
inline const jewel::AttachedProperty<std::string> HelpProperty{
    "Editor.Help", {}, jewel::Invalidation::None};
```

`AttachedProperty<T>` 复用 `PropertyDescriptor<T>` 的读写、观察、绑定和声明比较。值按需存放在目标控件上。选择 `None` 只推进属性版本，`Visual` 更新视觉状态，`Paint` 使绘制内容失效，`Measure` 请求重新测量。相等的重复写入不失效；不可比较的值每次写入都视为变化。

## 绑定后谁拥有订阅

`widget.bindProperty` 要求实例已关联调度器（`isAttached()` 为真），不要求已进入控件树。即使当前线程有调度器，分离构建器也没有所属调度器，直接安装绑定会在读取数据源和订阅之前抛出 `jewel::LogicError`。请改用 `Element(builder).withBinding(key, binding)`，让协调器在挂载时安装绑定。

控件按键持有订阅。重新绑定时先断开旧订阅，再推入新值，避免新值写回旧数据源。元素重建时，改成普通值或省略该键都会解除原声明绑定；省略键不会重置控件当前值，也不会移除后来通过 `widget.bindProperty` 安装的实例绑定。

同一个属性键只采用最后一条有效声明，普通值和绑定共用这条规则。被覆盖的绑定不会先订阅再撤销，也不会把后面的普通值写回数据源。

重复协调同一份元素，或通过 `withProperty` 修改其他属性时，未替换的绑定会重新读取当前值并复用订阅。再次调用 `withBinding` 会创建新的绑定声明，即使数据源相同也会重新订阅。

后台源变化时，控件绑定通过所属调度器投递更新；换绑或卸载前已排队的旧更新会被丢弃。如果数据源在订阅过程中同步触发换绑，旧订阅随后发出的值也不会写入控件或新数据源。直接订阅模型属性的普通回调仍在写入线程执行。反向更新只在 `binding.canWrite()` 为真时安装。当前模式限制见 [Binding 的方向说明](../core/Binding.md)。
