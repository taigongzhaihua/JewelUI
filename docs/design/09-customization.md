# 09 · 控件定制：外观模板与行为扩展

本分册定义使用者如何在不修改框架源码的前提下，定制**既有控件的外观与行为**，以及如何编写可复用的自定义控件。

---

## 1. 目标与边界

- 外观可定制：从简单 token 覆盖，到完整替换控件视觉树。
- 行为可定制：事件处理、附加行为、子类化、组合、自定义控件。
- 模板与行为分离：模板只描述视觉，行为只描述逻辑；二者可独立替换。
- 所有扩展使用公开 API，不接触内部头、不依赖第三方类型。
- 扩展在 UI 线程运行；生命周期由控件管理；不得产生悬垂引用。
- 定制后的控件仍参与布局、命中测试、动画、无障碍与设计语言 token。

---

## 2. 定制等级

| 等级 | 手段 | 适用场景 | 是否改变逻辑 |
| --- | --- | --- | --- |
| 1 | 外观属性 / Theme token | 改颜色、圆角、字体、间距 | 否 |
| 2 | `ControlTemplate`（实例） | 改单个控件的视觉结构 | 否 |
| 3 | `TemplateRegistry`（类型 + key） | 应用级统一换模板 | 否 |
| 4 | `Behavior` 附加 | 给任意控件增加交互逻辑 | 是（增量） |
| 5 | 子类化 / 自定义控件 | 新逻辑、新绘制、新模板契约 | 是 |
| 6 | 替换 DesignPack（分册 08） | 全局外观风格 | 否 |

优先级：

```text
实例 templateOverride
  > 类型 + key 的 TemplateRegistry
    > 当前 DesignPack 默认模板
      > 控件自带的 static defaultTemplate
        > 直接 paint()（叶控件）
```

行为不参与外观优先级；多个 Behavior 按附加顺序执行，可用 `priority` 调整。

---

## 3. 外观定制

### 3.1 轻量覆盖：外观属性

```cpp
button.background(SolidBrush{Color::fromHex(0xFFB3261E)});
button.cornerRadii(CornerRadii::uniform(20.0f));
// 声明式等价写法，可逐项绑定：
Element danger = Button("删除")
    | properties::Background << dangerBrush
    | properties::CornerRadii << CornerRadii::uniform(20.0f);
```

- 只覆盖写过的项；未覆盖部分继续使用控件默认值与 Theme token。
- 适合颜色/圆角/边框/字体等局部调整，不改变视觉树结构。
- 每项各有一把属性键，因此可以只绑其中一项；内边距与不透明度直接用
  `Widget::padding()`/`Widget::opacity()`。
- 仍受设计语言语义约束（例如高对比度下应有可见焦点）。

### 3.2 完整模板：`ControlTemplate`

```cpp
class Control;

struct TemplatePart {
    std::string_view name;
    bool required;
};

struct ControlTemplate {
    using BuildFn = std::function<Element(const Control& control, const Theme& theme)>;

    BuildFn build;
    std::vector<TemplatePart> parts;

    Element instantiate(const Control& control, const Theme& theme) const;
};

class Control {
public:
    Control& templateOverride(ControlTemplate value);
    Control& templateKey(std::string_view key);
};
```

示例：自定义 Button 视觉树。

```cpp
ControlTemplate pillButton() {
    return ControlTemplate{
        .build = [](const Control& control, const Theme& theme) {
            return Border()
                .background(TemplateBinding<Brush>{ Button::Background })
                .borderBrush(TemplateBinding<Brush>{ Button::BorderBrushProperty })
                .borderThickness(TemplateBinding<std::optional<Thickness>>{ Button::BorderThicknessProperty })
                .shape(BoxShape{
                    .size = {},
                    .corners = { theme.cornerRadius(style::ShapeScale::Full),
                                  theme.cornerRadius(style::ShapeScale::Full),
                                  theme.cornerRadius(style::ShapeScale::Full),
                                  theme.cornerRadius(style::ShapeScale::Full) },
                })
                .padding(TemplateBinding<Thickness>{ Button::Padding })
                .child(
                    Stack()
                        .children({
                            ContentPresenter{},              // 自动绑定 Content
                        }));
        },
        .parts = {
            { "PART_ContentPresenter", true },
        },
    };
}
```

要点：

- 模板是普通 `Element` 树，由协调器挂载；不是独立渲染体系。
- `BuildFn` 的 `control` 参数是模板宿主；模板作者可按控件类型 `static_cast` 访问强类型属性。
- 模板只声明视觉结构；行为仍在 `Button` 内部。
- 模板中的 `TemplateBinding<T>` 自动订阅控件属性，属性变化只更新绑定目标，不重建整棵树。
- `ContentPresenter` 自动绑定 `Content` 属性；`ItemsPresenter` 用于列表类控件。
- 模板可声明 `parts`；控件在 `onApplyTemplate` 中查找并缓存。
- 没有"状态层"这个模板部件：交互反馈是控件自己的画法，模板只提供结构与绑定。

### 3.3 模板绑定 `TemplateBinding<T>`

```cpp
template <class T> class PropertyDescriptor;

template <class T>
class TemplateBinding : public Binding<T> {
public:
    explicit TemplateBinding(PropertyDescriptor<T> key);
};
```

- `PropertyDescriptor<T>` 是控件属性的稳定描述符（见 3.4）。
- 模板绑定读取当前模板宿主控件的属性，并在属性变化时更新。
- 支持双向绑定（例如 TextBox 的文本）。
- 类型不匹配在编译期报错；缺失部件在调试期报诊断。

### 3.4 属性描述符 `PropertyDescriptor<T>`

```cpp
template <class T>
class PropertyDescriptor {
public:
    using value_type = T;
    // 不透明；由控件静态声明
};

class Button : public ContentControl {
public:
    static const PropertyDescriptor<Brush> Background;
    static const PropertyDescriptor<BorderStyle> Border;
    static const PropertyDescriptor<Thickness> Padding;
    static const PropertyDescriptor<Element> Content;
    static const PropertyDescriptor<bool> IsEnabled;
};

class Widget : public DispatcherObject {
public:
    static const PropertyDescriptor<float> Opacity;
    static const PropertyDescriptor<Transform2D> Transform;
    static const PropertyDescriptor<float> CornerRadius;
    static const PropertyDescriptor<float> BlurRadius;
    static const PropertyDescriptor<Brush> Foreground;
};
```

- `PropertyDescriptor` 只用于模板绑定、样式选择、动画目标与诊断，不取代现有的流畅属性 API。
- 控件内部把 key 映射到属性存储；外观属性、Theme、模板绑定、动画共用同一属性系统。
- 自定义控件通过 `PropertyDescriptor` 暴露需要模板绑定的属性。

### 3.5 模板注册表与优先级

```cpp
class TemplateRegistry {
public:
    template <class T>
    void set(std::string_view key, ControlTemplate value);

    template <class T>
    const ControlTemplate* find(std::string_view key) const;
};

class Application {
public:
    TemplateRegistry& templates();
};

// 应用级注册
app.templates().set<Button>("Pill", pillButton());

// 实例选择
Button("Save").templateKey("Pill");
```

优先级：

1. 实例 `templateOverride`。
2. 类型 + key 的 `TemplateRegistry`。
3. 当前 DesignPack 的默认模板（分册 08）。
4. 控件自带的 `static defaultTemplate`。
5. 控件 `paint()` 直接绘制（叶控件）。

- 模板 key 为空时使用默认模板。
- 注册表按控件类型隔离；同 key 后注册覆盖先注册，并发出诊断。
- 主题切换不重建模板；模板中的 token 绑定自动更新。

### 3.6 模板生命周期

```text
控件挂载
  → 解析模板（实例 > 注册表 > DesignPack > 默认）
  → instantiate(control, theme) → Element 树
  → 协调器挂载模板树
  → onApplyTemplate()（此时部件可用）
  → 控件缓存部件、订阅模板内事件
```

- 模板替换：先独立挂载候选树，协调器在实际挂载位置记录各作用域的部件。校验控件默认模板和候选模板的部件契约后，才卸载旧树、接入新树与绑定并调用 `onApplyTemplate`。校验失败时保留旧树及订阅；首次挂载时可回退到控件默认模板。
- 主题切换：模板树不重建；`TemplateBinding`/token 更新。
- 模板构建在 UI 线程、挂载阶段执行；不做 I/O。
- 模板树参与 DisplayList 缓存与命中测试。

### 3.7 视觉状态

- 模板不声明状态组：控件用自己的 `VisualStateManager` 持有状态（分册 05 §10.4），在
  `paint()` 里按当前状态绘制；模板只提供结构与绑定。
- 每组一个枚举（`CommonStates` / `FocusStates` / `CheckStates` …），组间并行、组内互斥；
  控件主动 `goToState()` 切换，并用 `subscribe<TState>` 或 `onEnter/onExit` 驱动动画与失效。
- 状态切换的时长与曲线取 `MotionToken`；过渡由控件自己用 `Property` 与动画调度器实现。
- 用户模板只能改变结构，不得改变控件逻辑状态的含义。

### 3.8 直接绘制（叶控件）

- 无子部件、无模板需求的控件可重写 `paint()`，用 `PaintContext` 直接绘制 SDF/文本/图像。
- 适合 Badge、进度环、图表等叶控件。
- 仍必须使用 `Brush` 与 Theme token；命中测试由形状 SDF/路径提供。
- 若需要可替换外观，优先模板；直接绘制是最后手段。

---

## 4. 行为定制

### 4.1 事件与命令

```cpp
button.onClick([](const RoutedEventArgs&) { /* ... */ });

textBox.inputBindings({
    KeyGesture{ Key::Enter, Modifier::Control },
    command,
});
```

- 实例事件处理器适合一次性逻辑。
- `Command` 可绑定 ViewModel，支持 `CanExecute` 与自动禁用。
- 事件/命令不改变控件类型，不参与模板。

### 4.2 附加行为 `Behavior`

```cpp
class Behavior {
public:
    enum class EventOrder { Before, After };

    virtual ~Behavior();

    virtual void onAttached(Control& control) {}
    virtual void onDetached(Control& control) {}
    virtual void onEnabledChanged(bool enabled) {}

    bool isEnabled() const;
    void setEnabled(bool value);
    int priority() const;                       // 默认 0，越小越先执行
    EventOrder eventOrder() const;
    bool suppressDefault() const;               // 默认 false：只观察，不拦截
};

template <class TControl>
class Behavior<TControl> : public Behavior {
protected:
    TControl& control() const;                  // 类型安全的宿主
};

class BehaviorHandle {                          // 轻量句柄；由控件失效时自动置空
public:
    bool isValid() const noexcept;
};

class Control {
public:
    template <class B, class... Args>
    BehaviorHandle attach(Args&&... args);

    void detach(BehaviorHandle handle);
};
```

示例：拖拽行为。

```cpp
class DragBehavior : public Behavior<Control> {
public:
    void onAttached(Control& control) override {
        pressed_ = control.pointerPressed().subscribe([this](PointerEventArgs& e) {
            origin_ = e.position();
            control.capturePointer(e.pointerId());
        });
        moved_ = control.pointerMoved().subscribe([this](PointerEventArgs& e) {
            if (!e.isPressed()) return;
            control().transform(Transform2D::translation(e.position() - origin_));
        });
        released_ = control.pointerReleased().subscribe([this](PointerEventArgs& e) {
            control().releasePointer(e.pointerId());
        });
    }

    void onDetached(Control& control) override {
        control.releasePointerIfCaptured();
    }

private:
    Point origin_;
    Subscription pressed_, moved_, released_;
};

card.attach<DragBehavior>();
```

规则：

- 行为由控件拥有；控件卸载/销毁时自动 `onDetached`。
- 行为不得强引用控件；使用 `Behavior<T>::control()` 或 `WeakRef`。
- 行为在 UI 线程运行；跨线程输入通过既有 Dispatcher。
- 事件顺序：`Behavior` 默认在控件内置处理**之前**接收指针/键盘事件；可通过 `Behavior::eventOrder` 设为 `After`。
- 默认逻辑抑制：只有显式设置 `Behavior::suppressDefault = true` 时，行为标记 `handled` 才会阻止控件内置处理；默认只观察不拦截。
- 多行为按 `priority` + 附加顺序执行；冲突由行为自行协调或由控件提供仲裁点。
- 行为可订阅事件/属性、启动动画、驱动状态机，但不得替换控件的核心逻辑类型。
- 行为禁用时停止响应，但保留附加状态。

### 4.3 子类化既有控件

```cpp
class ConfirmButton : public Button {
protected:
    void onKeyDown(KeyEventArgs& e) override {
        if (e.key() == Key::Enter) {
            confirm();
            e.handled = true;
        }
        Button::onKeyDown(e);
    }

    void onApplyTemplate() override {
        Button::onApplyTemplate();
        // 可访问 PART_* 部件
    }
};
```

- 适合需要改变核心逻辑、增加状态或重写绘制的场景。
- 重写虚函数必须调用基类（除非明确替换行为）。
- 子类仍可使用设计语言模板；模板部件契约不变。
- 子类可声明新的 `PropertyDescriptor` 与模板部件。

### 4.4 组合与自定义控件

自定义控件和内置控件共用[属性与事件声明机制](../api/ui/Element.md#声明控件自己的属性和事件)。
普通属性保存在控件成员中，附加属性只用于给既有控件附加数据。`JEWEL_CONTROL` 提供类型标识、
实例工厂和有序快照。默认构造器应只设置稳定默认值，不捕获业务对象；实际挂载使用
`Dispatcher&` 构造器。派生控件需声明自己的类型和新增属性，不能沿用基类的默认表。

- 组合：用 `Component`/`Decorator` 包裹既有控件，不改变其类型。
- 自定义控件：继承 `Control`，实现 `measure`/`arrange`/`paint` 或 `build`（模板）。
- 自定义控件的 `measure`/`arrange` 必须只依赖传入约束与自身不可变数据；需要完全异步布局时提供纯 `LayoutNode` 快照，否则整窗回退到 UI 时间片布局（见分册 05 §5.6）。
- 自定义控件可提供 `static defaultTemplate`，也可由应用注册模板覆盖。
- 自定义控件必须：
  - 使用 Theme token；
  - 提供命中测试（SDF/路径/子控件）；
  - 支持键盘焦点与无障碍名称/角色；
  - 在模板替换时保持逻辑状态。

```cpp
class Knob : public Control {
public:
    static const PropertyDescriptor<float> Value;

    Knob& value(float v);
    float value() const;

protected:
    Size measure(Size available) override;
    void paint(PaintContext& ctx) override;
    void onPointerPressed(PointerEventArgs& e) override;
    void onPointerMoved(PointerEventArgs& e) override;
};
```

### 4.5 状态机与行为

- 控件内部状态机负责核心状态（如 Drag 的 Idle/Dragging）；
- 行为可以 `send` 事件到控件状态机，或拥有自己的状态机；
- 视觉状态由模板消费，不由行为直接操作视觉树；
- 行为与状态机的生命周期随控件卸载结束。

---

## 5. 模板与行为契约

### 5.1 模板部件

```cpp
class Button {
public:
    static constexpr std::array<TemplatePart, 1> kTemplateParts{{
        { "PART_ContentPresenter", true },
    }};
};
```

- 必需部件缺失 → 调试期诊断；控件仍应尽量降级运行。
- 可选部件缺失 → 静默跳过。
- 模板替换后重新查找部件；旧部件订阅必须释放。
- 部件查找：`template part<T>(std::string_view name)`。

### 5.2 行为与模板分离

- 模板不得调用业务逻辑；行为不得依赖模板内部结构（除非通过可选部件契约）。
- 控件逻辑只依赖部件契约，不依赖具体模板层级。
- 主题/设计语言切换只影响模板与 token，不影响行为。

### 5.3 无障碍

- 自定义模板必须保留无障碍节点（名称/角色/状态）。
- `ContentPresenter`/`ItemsPresenter` 自动维护内容语义。
- 焦点环、键盘可达性由模板与控件共同保证。
- 自定义控件需提供 `AutomationName`/`AutomationRole`（后续 UIA 映射）。

---

## 6. 公开扩展 API 与稳定性

```text
include/jewel/ui/
├─ control_template.hpp     # ControlTemplate/TemplateBinding/PropertyDescriptor
├─ state_machine.hpp        # StateMachine（信号 × 转移表）
├─ visual_states.hpp        # VisualStateManager（外观状态组）
├─ behavior.hpp             # Behavior/BehaviorHandle
├─ presenters.hpp           # ContentPresenter/ItemsPresenter
└─ controls/...             # 标准控件
```

- 扩展 API 不出现第三方类型；模板/行为只依赖公开 Element/Widget/Brush/Theme。
- `JEWEL_UI_EXTENSION_API_VERSION` 标记扩展契约版本；同一 MAJOR 内向后兼容。
- 模板/行为不承诺跨编译器 ABI（推荐静态链接）。
- 模板作者可使用 `jewel::style` token 与 Theme，但不得依赖 DesignPack 私有类型。

---

## 7. 示例

### 7.1 应用级模板

```cpp
auto pill = pillButton();
app.templates().set<Button>("Pill", pill);

Button("Confirm").templateKey("Pill");
```

### 7.2 实例级模板

```cpp
Button("Delete")
    .templateOverride(dangerButton())
    .onClick([](const RoutedEventArgs&) { /* ... */ });
```

### 7.3 行为

```cpp
card.attach<DragBehavior>();
card.attach<HoverGlowBehavior>(/* args */);
```

### 7.4 自定义控件 + 默认模板

```cpp
class Knob : public Control {
public:
    static Element defaultTemplate(const Knob& knob, const Theme& theme) {
        return Stack()
            .children({
                Arc{ .value = TemplateBinding<float>{ Knob::Value } },
                ContentPresenter{},
            });
    }
};
```

### 7.5 模板替换保持状态

```cpp
auto handle = knob.templateOverride(knobTemplate());
// 逻辑值、焦点、动画通道保持不变
```

---

## 8. 线程、生命周期与性能

- 模板构建、`onApplyTemplate`、行为附加/分离均在 UI 线程。
- 控件拥有模板树与行为；卸载时逆序分离行为、卸载模板树。
- `TemplateBinding` 使用弱引用，模板卸载自动退订。
- 行为不得捕获控件强引用；调试期检测循环引用。
- 模板只在以下情况重建：模板 key 变化、实例模板替换、结构型主题变化（字体族等）。
- 颜色/Token 变化走绑定更新，不重建模板。
- 无行为/无模板覆盖时零额外开销；模板块参与 DisplayList 缓存。

---

## 9. 测试

- 模板：实例覆盖、注册表优先级、默认模板回退、可选/必需部件、模板替换、状态保留。
- 行为：附加/分离、禁用、多个行为顺序、捕获释放、卸载清理、泄漏检测。
- 自定义控件：布局、命中、焦点、键盘、无障碍、主题切换。
- Golden：自定义模板在 MD3/Fluent2、Light/Dark、DPI 变化下的截图。
- 线程：跨线程访问断言；行为不得在后台线程操作控件。
- 性能：无定制时无回归；大量行为附加时附加/分离线性可预期。

---

## 10. 验证标准

- [ ] 用户可在不修改框架源码的情况下替换 Button/TextBox 等标准控件的视觉树。
- [ ] 同一控件类型可同时存在多种命名模板，实例可选择。
- [ ] 模板替换后控件逻辑状态、焦点、动画连续。
- [ ] 模板绑定属性变化只更新目标，不重建整棵树。
- [ ] 行为可附加到任意控件，卸载时自动分离且无泄漏。
- [ ] 多个行为按确定顺序执行，禁用/启用行为不影响其他行为。
- [ ] 自定义控件既能直接绘制，也能提供默认模板。
- [ ] 自定义模板通过 MD3/Fluent2、Light/Dark、高对比度 Golden。
- [ ] 扩展 API 不向公开头文件泄漏第三方类型。
- [ ] 模板/行为代码通过线程归属与生命周期检查。

---

## 11. 开放问题

1. 是否需要类似 XAML 的模板字符串语法，还是保持 C++ 函数式模板？
2. `PropertyDescriptor<T>` 是否公开为完整的属性系统（支持附加属性），还是仅模板绑定用途？
3. 行为冲突是否需要框架级仲裁/优先级策略，还是交给应用？
4. 是否允许模板/行为以插件 DLL 形式热加载？若需要，ABI 与安全模型如何定义？
5. 模板部件契约是否需要机器可读的元数据（用于设计器/校验工具）？
6. 自定义控件是否允许覆盖设计语言模板，还是必须自带默认模板？
