# Control：交互状态、外观与模板

[Widget](Widget.md) → `Control` · [公开声明](../../../include/jewel/ui/control.hpp) · [状态测试](../../../tests/unit/ui/control_state_tests.cpp)

`jewel::Control` 为节点增加焦点、启用状态、模板外观和行为。它不自动实现“按下就执行业务命令”。需要普通按钮时直接用 [Button](../controls/Button.md)，要承载一个内容片段时派生 [ContentControl](ContentControl.md)。

把控件原型转换为 `Element` 时，`name()`、`focusOnPress()` 和继承的 `blur()` 设置会随快照保存。后续修改原型不会改变已有快照；用新快照重新协调时，也可以清空名称、关闭按下聚焦或将模糊半径恢复为零。`focusOnPress()` 保存的是获取焦点的策略，不是当前焦点状态。

## 让自定义类型既能声明又能创建实例

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/control.hpp>
#include <cassert>

class Indicator final : public jewel::Control {
public:
    Indicator() = default;
    explicit Indicator(jewel::Dispatcher& ui) : Control(ui) {}
    jewel::TypeId typeId() const noexcept override { return typeIdOf<Indicator>(); }
    JEWEL_INSTANCE_FACTORY(Indicator)
protected:
    jewel::Size measure(jewel::Size) override { return {16.0f, 16.0f}; }
};

void checkControl() {
    jewel::Dispatcher ui;
    Indicator declaration;
    const auto factory = declaration.instanceFactory();
    assert(factory.create && factory.type == declaration.typeId());
    auto instance = factory.create(ui);
    auto* dot = dynamic_cast<Indicator*>(instance.get());
    assert(dot && dot->isEnabled());
    dot->enabled(false);
    assert(dot->controlState() == jewel::ControlState::Disabled);
}
```

这是验证工厂的最小骨架，没有绘制指示点。无参构造用于临时描述，带调度器的构造用于挂载。宏只负责创建**空实例**，不会复制构建器里任意新增的成员。自定义属性也要纳入声明，例如用 [Element](Element.md) 的 `withProperty`。继承工厂但换了 `typeId()` 时，类型不一致的工厂会被丢弃；若注册表也找不到类型，协调器会警告并跳过它。

## 交互状态不是互斥开关

| 设置或查询 | 语义 |
| --- | --- |
| `enabled(bool)`、`isEnabled()` | 基类默认启用。改变时使绘制失效并调用 `onEnabledChanged`，组合控件可同步内部输入控件 |
| `focusable(bool)`、`tabIndex(int)` | 控制是否可聚焦和遍历顺序，默认分别为真和 0；派生控件可改默认值 |
| `focusOnPress(bool)` | 默认关闭。开启后，指针按下可选择它为焦点目标，仍要求它可聚焦 |
| `isPointerOver()`、`isPressed()`、`isFocused()` | 分别查询悬停、按下、焦点，可同时成立 |
| `controlState()` | 需要单个状态时按 `Disabled → Pressed → PointerOver → Focused → Normal` 取第一个成立项 |

例如键盘已聚焦、鼠标又移入时，`controlState()` 可以是 `PointerOver`。绘制独立焦点环要看 `isFocused()`。自定义非矩形控件可覆盖 `surfaceGeometry()`；调用方显式指定的 `hitTestShape()` 优先。

## 样式、模板和行为的生命周期

`SearchBox`、`NumberBox`、`Menu`、`TreeView` 和 `TreeViewItem` 自行管理内部子树。会替换该子树的模板会被拒绝并记录警告；请使用控件自身的属性配置内容。

`background`、`foreground`、`borderBrush`、`borderThickness`、`shadow` 等是控件级覆盖。自绘时使用对应的 `resolve…` 方法把设计包默认值与覆盖合并。盒形边框使用 `resolveBorderStyle`，自定义几何使用 `resolveBorder`，两者共享[边框覆盖规则](../controls/Border.md)。`resolveFont(tokenFont)` 先取有效的完整 `font()` 或默认字体，再逐项应用 `fontFamily`、`fontSize`、`fontWeight`、`fontStyle`。将可选项设为 `std::nullopt` 可撤回该项，而非设置一个零值。

`templateKey` 指定注册名称，`templateOverride` 提供实例模板。`hasTemplateInstance()` 为真时，框架跳过控件自身主体的 `paint()`。在 `onApplyTemplate()` 里重新查找 `part<T>("名称")`，名称缺失或类型不符会返回空指针。模板一旦替换，不能继续依赖旧部件地址。

注册表变更在下次协调时生效。修改其他控件或未命中的模板键不会重建当前模板，也不会清空其中的编辑状态。实例覆盖优先于注册表；没有实例覆盖时，替换或删除命中项、为原先使用默认模板的控件补上匹配键，都会重新解析并试装模板。

直接更换模板或命中新的注册项时，已有内容按原顺序迁到 `PART_Items`（优先）或 `PART_Content`，保留控件实例、编辑状态和绑定。宿主自身也有模板时，内容进入其内部的可写宿主。回到无模板状态时，内容移回控件本身。**纯视觉模板没有可写宿主，会卸载原内容**；清除模板不会自动找回已卸载的实例。请把需要通过名称访问或绑定的部件放在可替换内容区域之外，否则试装会被拒绝。

## 声明行为与手动附加

要在默认动作之外观察点击、空格或回车，可使用内置的 [ActivationBehavior](../../../include/jewel/ui/behaviors/activation_behavior.hpp)：

```cpp
#include <jewel/ui/behaviors/activation_behavior.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element saveButton(jewel::Command save, jewel::Command recordActivation) {
    using namespace jewel;
    using namespace jewel::properties;
    return Button("Save")
        | OnCommand << save
        | behavior<ActivationBehavior>(recordActivation);
}
```

也可通过 `control.attach<jewel::ActivationBehavior>(callback)` 安装并保留句柄。行为只在启用控件的目标阶段响应：同一指针主键按下并在控件内释放，或按下空格、回车。它先执行额外回调，不设置 `handled`，不替代默认处理。它观察的是输入手势，不是业务执行结果；直接调用 `performClick()` 不会触发它。自定义控件需要能获得焦点才能接收键盘输入。

自定义行为也遵循相同的附加和协调规则：

```cpp
const auto logSave = jewel::behavior<ClickLog>(std::string("save"));
const auto save = jewel::Button("Save") | logSave;
jewel::Element secondary = save | jewel::properties::Variant << "outlined";
```

`ClickLog` 是应用定义的 `Behavior` 子类。管道只接受 `Control` 及其派生类作为行为宿主。每个挂载的控件独立构造行为实例；快照只携带声明，不复制运行状态和手动附加的实例。相同类型最后一次声明生效，保留该类型首次声明的位置。重新协调时，构造参数类型相同且逐项相等就保留实例，配置改变只替换对应行为，删除声明则分离。不可比较的参数（例如捕获式 lambda）只有复用同一份声明才保留实例。参数按值保存，文本建议用 `std::string`，裸指针按地址比较且不延长对象寿命。

`attach<B>(args...)` 返回可移动的 [BehaviorHandle](../../../include/jewel/ui/behaviors/behavior_handle.hpp)。同类型重复附加返回空句柄。必须保存句柄，丢弃临时返回值会立即分离。提前结束用 `detach(std::move(handle))`；`release()` 则**放弃自动分离**并返回标识，之后可 `detachById(id)`。在控件所属 UI 线程管理这些关系。

若手动实例先存在，声明不会抢占其所有权。释放手动实例后，下一次协调仍有该声明才会补上行为。声明实例已存在时，手动附加同类型仍返回空句柄。

每次分发按开始时的附加标识确定候选行为，优先级相同时按附加顺序执行。回调中分离的待执行行为会被跳过，新附加的行为从下一次分发开始参与。行为可以分离自身，`onDetached` 立即执行，但当前对象保留到处理结束并完成 `suppressDefault()` 判断。控件析构时先移除全部附加关系，再逐个通知，不接受新行为。
