#pragma once

#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class RepeatPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Repeat",
        .group = "集合",
        .description = "增删记录，观察可观察集合驱动的行更新。",
        .sourcePath = "samples/control_gallery/pages/repeat_page.hpp",
    };

    explicit RepeatPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        notes.add("第一条记录");
        notes.add("第二条记录");
        notes.add("第三条记录");
        content(exampleLayout(info, {demoCase(
            "动态行", "Repeat() | properties::Source << itemsSource(notes,\n"
                      "    [](const std::string& note, std::size_t) {\n"
                      "        return TextBlock(note) | Key << note;\n"
                      "    }) | Spacing << 4.0f", preview())}));
    }

private:
    ObservableCollection<std::string> notes;
    int nextNote = 4;

    Element preview() {
        return Column() | Spacing << (8.0f) | Children << Elements{
            Row() | Spacing << (8.0f) | Children << Elements{
                Button("加一行")
                    | Variant << actionButtonVariant()
                    | OnCommand << [this] {
                        notes.add("第 " + std::to_string(nextNote++) + " 条记录");
                    },
                Button("去掉一行")
                    | Variant << subtleButtonVariant()
                    | OnCommand << [this] {
                        if (notes.size() > 0) {
                            notes.removeAt(notes.size() - 1);
                        }
                    },
                text("重复器：行的数据在集合里", Scale::BodyMedium),
            },
            Repeat()
                | properties::Source << itemsSource(notes, [](const std::string& note, std::size_t) {
                    return TextBlock(note)
                        | Key << note
                        | properties::TypeScale << Scale::BodyMedium
                        | properties::HorizontalAlignment << HorizontalAlignment::Left;
                })
                | Spacing << 4.0f,
        };
    }
};

} // namespace gallery
