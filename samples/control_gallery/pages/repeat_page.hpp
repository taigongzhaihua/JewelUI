#pragma once

#include <jewel/ui/controls/repeat.hpp>

#include "../control_page.hpp"

namespace gallery {

class RepeatPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Repeat",
        .group = "集合",
        .description = "增删记录，观察可观察集合驱动的行更新。",
        .code = "Repeat().spacing(4.0f)",
    };

    explicit RepeatPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        notes.add("第一条记录");
        notes.add("第二条记录");
        notes.add("第三条记录");
        content(exampleLayout(info, preview()));
    }

private:
    ObservableCollection<std::string> notes;
    int nextNote = 4;

    Element preview() {
        return Column().spacing(8.0f).children({
            Row().spacing(8.0f).children({
                Element(Button("加一行"))
                    .withProperty(Button::VariantProperty, actionButtonVariant())
                    .withCommand(Command(
                        [this] { notes.add("第 " + std::to_string(nextNote++) + " 条记录"); })),
                Element(Button("去掉一行"))
                    .withProperty(Button::VariantProperty, subtleButtonVariant())
                    .withCommand(Command([this] {
                        if (notes.size() > 0) {
                            notes.removeAt(notes.size() - 1);
                        }
                    })),
                text("重复器：行的数据在集合里", Scale::BodyMedium),
            }),
            Element(Repeat()
                        .source(itemsSource(notes,
                                            [](const std::string& note, std::size_t) {
                                                return Element(TextBlock(note))
                                                    .withKey(note)
                                                    .withProperty(TextBlock::TypeScaleProperty,
                                                                  Scale::BodyMedium)
                                                    .withProperty(Widget::HorizontalAlignmentProperty,
                                                                  HorizontalAlignment::Left);
                                            }))
                        .spacing(4.0f)),
        });
    }
};

} // namespace gallery
