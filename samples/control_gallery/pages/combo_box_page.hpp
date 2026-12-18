#pragma once

#include <jewel/ui/controls/combo_box.hpp>

#include "../control_page.hpp"

namespace gallery {

class ComboBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ComboBox",
        .group = "选择",
        .description = "展开下拉菜单，选择一项或按 Esc 取消。",
        .code = "ComboBox().items({\"列表\", \"网格\", \"紧凑\"})",
    };

    explicit ComboBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<int> comboIndex{-1};

    Computed<std::string> caption =
        computed([this] { return std::string("下拉选择：" + comboLabel(comboIndex.get())); });

    static std::vector<std::string> comboOptions() { return {"列表", "网格", "紧凑"}; }

    static std::string comboLabel(int index) {
        const std::vector<std::string> options = comboOptions();
        if (index < 0 || index >= static_cast<int>(options.size())) {
            return "未选择";
        }
        return options[static_cast<std::size_t>(index)];
    }

    Element preview() {
        return Row().spacing(12.0f).children({
            Element(ComboBox())
                .withProperty(ComboBox::ItemsKey, comboOptions())
                .withProperty(ComboBox::PlaceholderKey, std::string("请选择…"))
                .withProperty(Widget::MaxWidthKey, 200.0f)
                .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                .withBinding(ComboBox::SelectedIndexKey, bindTwoWay(comboIndex)),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
