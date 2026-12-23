// 在不改动框架源码的前提下替换内置控件的外观（设计 05 §7.5，里程碑 S4.4）。
//
// 模板就是普通的 `Element` 树：名为 `PART_Background` 的 `Border`、名为
// `PART_Label` 的 `TextBlock`，以及一条把按钮文本送入标签的模板绑定。
// 其余职责（输入、焦点、禁用状态）仍留在控件里，模板只描述视觉树。

#include <jewel/core/geometry.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/template_registry.hpp>
#include <jewel/ui/properties.hpp>

#include <iostream>

namespace {

jewel::ControlTemplate flatButtonTemplate() {
    using namespace jewel::properties;
    jewel::Element frame = jewel::Border()
        | Part << "PART_Background"
        | Padding << jewel::Thickness{12.0f, 8.0f, 12.0f, 8.0f}
        | Children << jewel::Elements{jewel::TextBlock() | Part << "PART_Label"};

    return jewel::ControlTemplate(frame)
        .part<jewel::Border>("PART_Background")
        .part<jewel::TextBlock>("PART_Label")
        // `TextBlock::TextProperty` 跟随 `Button::TextProperty`，因此修改按钮文字
        // 只会重绘标签，不会重建整棵树。
        .bind(jewel::Button::TextProperty, "PART_Label", jewel::TextBlock::TextProperty);
}

} // namespace

int main() {
    // 空键表示该类型的默认模板，应用构建的每个 `Button` 都会使用这个外观。
    // 单个实例也可以调用 `templateOverride` 单独覆盖。
    jewel::TemplateRegistry& templates = jewel::defaultTemplateRegistry();
    templates.add(jewel::Button::typeTag(), "", flatButtonTemplate());

    std::cout << "registered " << templates.size() << " template(s)\n";
    std::cout << "priority: instance override > keyed entry > default entry > control paint\n";
    return 0;
}
