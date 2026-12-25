# Element：描述一棵可以重建的树

[公开声明](../../../include/jewel/ui/element.hpp) · [协调测试](../../../tests/unit/ui/reconciler_tests.cpp) · [运行时节点](Widget.md)

`jewel::Element` 保存“希望界面是什么样”的快照，不是屏幕上的控件。`Button("保存")` 这样的临时对象完成转换后可以销毁；挂载时，框架根据描述创建或更新有线程归属的实例。需要在重建后仍保留的业务状态应由模型或 [Component](Component.md) 持有。

## 用属性管道声明控件

包含 [properties.hpp](../../../include/jewel/ui/properties.hpp)，用 `<<` 提供值，用 `|` 组合声明。`<<` 优先级更高，不需要额外括号。

**破坏性变更**：`Element` 不再提供 `with…` 派生方法。键、部件名、属性值、绑定、命令和行为均通过管道声明。已有快照需要设置控件专属属性或行为时，先用 `as<T>` 恢复具体类型，例如 `base | as<Button> | Text << label`。已挂载实例仍使用 `setProperty`、`getProperty`、`bindProperty` 和 `observeProperty`。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/tooltip_service.hpp>

jewel::Element actions(jewel::Binding<std::string> label) {
    using namespace jewel;
    using namespace jewel::properties;
    return Grid() | Key << "actions" | ColumnSpacing << 8.0f | Children << Elements{
        Button() | Key << "save" | Text << label | MinWidth << 120.0f | Grid::Column << 0,
        Button() | Key << "delete" | Text << "删除" | Grid::Column << 1
            | TooltipService::Text << "删除所选项目"
            | TooltipService::Placement << PopupPlacement::Above,
    };
}
```

- 普通属性按左侧具体类型查找，包括继承的属性。`Text` 在按钮上选择 `Button::TextProperty`。遇到类型同名时可用 `namespace p = jewel::properties;` 和 `p::Text` 等限定名。
- 附加属性由提供者限定，例如 `Grid::Column` 是 `Grid::ColumnProperty` 的引用，不会创建新属性。自定义 `AttachedProperty<T>` 和 `DecorationProperty<T>` 也可直接使用 `<<`。
- 字符串字面量可直接传给字符串属性。数值应避免窄化，例如透明度用 `0.8f`。绑定类型必须与属性一致，挂载时才读取并订阅。同一属性的最后一次声明生效。
- 从控件开始管道时，只接受未关联调度器的控件右值。第一次 `|` 提取控件的初始快照，后续操作记录覆盖项，不再引用原控件。也可以从已有 `Element` 派生。转换到 `Element` 时合并属性；控件写入函数在挂载或协调时应用声明，原有属性按控件的快照顺序应用，新增装饰按首次声明顺序排列。

## 协调键、模板部件与子树

`Key`、`Part` 和 `Children` 写入元素结构，不占用属性表，也不接受绑定。可以放在管道首项或与普通属性交错使用。重复声明同一项时以最后一次为准。

```cpp
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element labelFrame() {
    namespace p = jewel::properties;
    return jewel::Border() | p::Part << "PART_Background" | p::Children << jewel::Elements{
        jewel::TextBlock() | p::Key << "label" | p::Part << "PART_Label"
    };
}
```

- `Key` 标识同级元素，`Part` 供模板查找部件，两者互不替代。`<<` 会立即保存名称内容，可传 `std::string_view`；空字符串清除对应名称。
- `Children` 整体替换对外开放的子元素列表，不会覆盖控件自行管理的内部子树。

## 命令与事件

用 `Button("保存") | OnCommand << save` 声明无参主动作；需要事件参数时用 `Button("保存") | OnClick << [](const RoutedEventArgs& args) { /* ... */ }`。事件名和签名由具体控件决定，不会自动给控件添加新事件。非空命令只覆盖对应的主事件，移除命令后恢复快照中的处理器。详见[命令与事件](Command.md)。

## 行为修饰项

`Button("保存") | OnCommand << save | behavior<ActivationBehavior>(record)` 让附加行为先观察激活手势，再由按钮执行默认命令。`behavior<B>(args...)` 位于 `jewel` 命名空间，只保存构造配置，可在管道之间复用。已有按钮快照可用 `base | as<Button> | behavior<B>(args...)` 派生。详见[声明行为与手动附加](Control.md#声明行为与手动附加)。

## 用 auto 保存和派生声明

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/properties.hpp>

auto saveButton() {
    using namespace jewel::properties;
    std::string label = "保存";
    return jewel::Button() | Text << label.c_str() | MinWidth << 120.0f;
}

void buildButtons() {
    using namespace jewel::properties;
    const auto base = saveButton();
    jewel::Element enabled = base;
    jewel::Element disabled = base | Enabled << false;
}
```

`auto` 保存的是拥有数据的声明值，不是控件引用。字符串属性在加入管道时就复制字符内容，绑定则在挂载时才订阅。属性描述符仍须长期有效；保存尚未加入管道的 `Text << pointer` 或使用视图、自定义回调时，调用者负责其引用的对象寿命。

继续管道可能改变声明的 C++ 类型，派生时使用新变量。需要跨类型存储、重复挂载或复用同一不可变快照时，先保存为 `Element`；每次从具名声明转换都会生成新快照。已挂载控件用 `setProperty`、`bindProperty` 更新。

自定义控件若已有 `CaptionProperty` 静态描述符，可在自己的命名空间写 `JEWEL_PROPERTY_SELECTOR(Caption)`，再用 `MyControl() | my_ui::Caption << "标题"`。同名选择器可复用，不必修改框架或维护运行时注册表。

### 声明控件自己的属性和事件

```cpp
namespace ratings {
struct RatingControl : jewel::Control {
    RatingControl() = default;
    explicit RatingControl(jewel::Dispatcher& dispatcher) : Control(dispatcher) {}
    JEWEL_CONTROL(RatingControl, jewel::Control, RatingProperty, StarCountProperty)
    JEWEL_PROPERTY(float, Rating, 0.0f, Paint)
    JEWEL_PROPERTY(int, StarCount, 5, Measure)
    JEWEL_EVENT(RatingChanged, float)
    JEWEL_EVENTS(&RatingControl::jewelRatingChanged)

    void choose(float value) {
        setProperty(RatingProperty, value);
        raiseRatingChanged(value);
    }
};
JEWEL_PROPERTY_SELECTOR(Rating)
JEWEL_PROPERTY_SELECTOR(StarCount)
JEWEL_EVENT_SELECTOR(RatingChanged)
}

using namespace ratings;
jewel::Element stars = RatingControl() | Rating << 4.5f | StarCount << 5
                                       | OnRatingChanged << [](float value) { /* 保存评分 */ };
```

`JEWEL_CONTROL` 放在 `public` 区，依次列出本类新增的描述符，顺序决定协调写入顺序。
`JEWEL_PROPERTY` 生成普通成员和描述符，使用 `getProperty` / `setProperty` 访问；
有范围联动的属性可以直接列出手写描述符。`Rating << jewel::bind(source)` 走相同的写入路径。
`JEWEL_EVENTS` 列出本类所有事件的处理器成员指针，成员名为 `jewel` 加事件名。
移除管道事件后恢复构建器原处理器，原处理器为空则清除回调。事件由控件显式触发，
属性重放不会自动触发用户操作事件。每个新短名在命名空间导出一次，已有短名直接复用。

## 从已有 Element 派生

`Element` 不保留静态控件类型。`Widget` 通用属性、附加属性、结构声明和 `OnCommand` 可直接追加；控件专属属性、事件和行为则先用 `as<T>` 检查实际宿主。检查前已追加的通用项会保留。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/properties.hpp>
#include <cassert>

void checkDeclarations() {
    using namespace jewel;
    using namespace jewel::properties;
    Element base = Button("打开");
    auto copy = base;
    Element recent = base | Key << "recent" | Grid::Row << 0 | MinWidth << 120.0f;
    Element other = base | as<Button> | Key << "other" | Text << "浏览…";
    Element row = Row() | Spacing << 8.0f | Children << Elements{recent, other};
    assert(base == copy && base.key().empty());
    assert(base != recent && base.type() == recent.type());
    assert(row.children().size() == 2 && row.children()[1].key() == "other");
    Element missing = Element{} | Key << "missing";
    assert(!missing.isValid());
}
```

`as<T>` 在组合时精确比较 `Widget::typeIdOf<T>()`，不会创建控件或查找继承关系。`Chip` 不能用 `as<Button>`，自定义控件需用自己的 `typeIdOf<T>()` 作为类型标识。类型不匹配或对空元素使用 `as<T>` 会抛出 `LogicError`；空元素经过通用派生仍为空。未恢复类型时，`base | Text << "内容"` 在编译期被拒绝。

派生不修改原快照。仅改键、部件名、命令或子树时共享原属性表；修改属性或行为时才复制表。控件自行管理的内部子树仍不允许用 `Children` 替换。

`operator==` 判断是否共享同一个快照，不做整棵树的内容比较。两个分别构造的按钮即使文字一样也未必相等。管道返回新声明，忽略返回值不会修改原描述。

| 写入方式 | 读取或消费方式 | 适合保存什么 |
| --- | --- | --- |
| `Key << id` | `key()` | 在同一父节点下保持身份的业务键 |
| `Part << name` | `part()`、`Control::part<T>` | 模板内部约定的部件名，不参与列表项身份匹配 |
| `Text << value` | 挂载后 `getProperty(Button::TextProperty)`（以按钮为例） | 已知类型的立即值，同一键重复声明时后者覆盖前者 |
| `Text << binding` | 挂载时读取并订阅 | 用模型持续提供值，详见 [PropertyDescriptor](PropertyDescriptor.md) |
| `Grid::Row << 2` | 挂载后 `getProperty(Grid::RowProperty)` | 附加键与普通键共用属性表，也可以写 `Grid::Row << binding` |
| `OnCommand << command` | `command()`，未指定时为空指针 | [控件激活时执行的动作](Command.md) |
| `behavior<B>(args...)` | 挂载后 `hasBehaviorType(behaviorTypeOf<B>())` | [声明控件行为](Control.md)，同类型最后一次配置生效 |

`Element{}` 表示无内容，`isValid()` 为假，不能用 `Key << id` 把空元素变成控件。`type()` 是控件类型标识；`version()` 来自原型自身的属性版本，分离构建器通常为 0。两个快照的版本相同不代表回调相同，单独替换或清空回调也会在下次协调时生效。`children()` 返回声明顺序的只读视图，保存视图时必须保留对应快照。

## 更新列表时怎样复用实例

假设有两个可编辑行 A、B，用户已在 B 输入草稿。重建后把 B 排在 A 前面：

- 使用稳定键 `"a"` 和 `"b"` 且控件类型不变，协调器可以移动原来的实例。每个同级键应唯一；不同父节点下允许同名。
- 没有键时按类型和顺序向前匹配。两个同类型行交换后，原位置的编辑状态可能对应了另一条业务记录。
- 同一键从输入框换成标签时，因类型不同会重新挂载。键不能把旧类型的内部状态转换成新类型。

附加属性不再使用 `TypeId` 和 `AttachedValue`。只改一项时，直接写 `child | Grid::Row << 2` 或 `child | TooltipService::ShowDelay << std::chrono::milliseconds{200}`，其余配置保持不变。移除声明时只清除原声明附加的键，不影响其他实例附加值。

`Dock::dock` 等价于设置 `Dock::Side`，`Canvas::place` 同时设置两个坐标。`Grid::cell` 会写入行、列和两个跨度（包括默认值），将行列限制到非负、跨度限制到至少 1。`Badge::attach` 和 `TooltipService::attach` 会写入整份选项，包括未指定字段的默认值，适合整体替换配置。
