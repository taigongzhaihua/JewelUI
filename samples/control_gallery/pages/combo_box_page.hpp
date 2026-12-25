#pragma once

#include <jewel/ui/controls/combo_box.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ComboBoxPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "ComboBox",
        .group = "选择",
        .description = "演示下拉选择、初始选中项与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/combo_box_page.hpp",
    };

    explicit ComboBoxPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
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

    Element combo() {
        return ComboBox()
            | Items << comboOptions()
            | Placeholder << "请选择…"
            | MaxWidth << 200.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left
            | SelectedIndex << bindTwoWay(comboIndex);
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "下拉选择",
                "ComboBox()\n"
                "    | Items << std::vector<std::string>{\"列表\", \"网格\", \"紧凑\"}\n"
                "    | Placeholder << \"请选择…\"\n"
                "    | SelectedIndex << bindTwoWay(comboIndex)",
                Row() | Spacing << (12.0f) | Children << Elements{combo(), text(bind(caption))},
                "展开后选择一项，或按 Esc 取消。"),
            demoCase(
                "初始选中项",
                "ComboBox()\n"
                "    | Items << std::vector<std::string>{\"列表\", \"网格\", \"紧凑\"}\n"
                "    | SelectedIndex << 1",
                Row() | Spacing << (12.0f) | Children << Elements{
                    ComboBox()
                        | Items << comboOptions()
                        | SelectedIndex << 1
                        | MaxWidth << 200.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left,
                },
                "由模型指定初始选中下标。"),
            demoCase(
                "禁用状态",
                "ComboBox()\n"
                "    | Items << std::vector<std::string>{\"列表\", \"网格\", \"紧凑\"}\n"
                "    | SelectedIndex << 0\n"
                "    | Enabled << false",
                Row() | Spacing << (12.0f) | Children << Elements{
                    ComboBox()
                        | Items << comboOptions()
                        | SelectedIndex << 0
                        | MaxWidth << 200.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left
                        | Enabled << false,
                },
                "禁用后不能展开下拉列表。"),
        };
    }
};

} // namespace gallery
