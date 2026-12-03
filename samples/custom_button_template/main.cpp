// Replaces the look of a built-in control without touching framework sources
// (design 05 §7.5, milestone S4.4).
//
// The template is an ordinary Element tree: a Border named PART_Background, a TextBlock
// named PART_Label and one template binding that feeds the button's text into the
// label. Everything else — input, focus, disabled state — stays in the control, so the
// template only describes the visual tree.

#include <jewel/core/geometry.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/template_registry.hpp>

#include <iostream>

namespace {

jewel::ControlTemplate flatButtonTemplate() {
    // The builder appends children; the part names travel on the Element, so build the
    // frame first and name it (and its label) afterwards.
    jewel::Element label = jewel::Element(jewel::TextBlock()).withPart("PART_Label");
    jewel::Element frame =
        jewel::Border().padding(jewel::Thickness{12.0f, 8.0f, 12.0f, 8.0f}).children({label});
    frame = frame.withPart("PART_Background");

    return jewel::ControlTemplate(frame)
        .part<jewel::Border>("PART_Background")
        .part<jewel::TextBlock>("PART_Label")
        // `TextBlock::TextKey` follows `Button::TextKey`, so relabeling the button
        // repaints the label without rebuilding the tree.
        .bind(jewel::Button::TextKey, "PART_Label", jewel::TextBlock::TextKey);
}

} // namespace

int main() {
    // The empty key is the type's default template, so every Button an application
    // builds picks this look up. A single instance can also call `templateOverride`.
    jewel::TemplateRegistry& templates = jewel::defaultTemplateRegistry();
    templates.add(jewel::Button::typeTag(), "", flatButtonTemplate());

    std::cout << "registered " << templates.size() << " template(s)\n";
    std::cout << "priority: instance override > keyed entry > default entry > control paint\n";
    return 0;
}
