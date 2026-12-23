#pragma once

#include <jewel/ui/controls/combo_box.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ComboBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ComboBox",
        .group = "选择",
        .description = "演示下拉选择、初始选中项与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/combo_box_page.hpp",
    };

    explicit ComboBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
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
            | properties::Items << comboOptions()
            | properties::Placeholder << "请选择…"
            | properties::MaxWidth << 200.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left
            | properties::SelectedIndex << bindTwoWay(comboIndex);
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "下拉选择",
                "ComboBox()\n"
                "    | properties::Items << std::vector<std::string>{\"列表\", \"网格\", \"紧凑\"}\n"
                "    | properties::Placeholder << \"请选择…\"\n"
                "    | properties::SelectedIndex << bindTwoWay(comboIndex)",
                Row().spacing(12.0f).children({combo(), text(bind(caption))}),
                "展开后选择一项，或按 Esc 取消。"),
            demoCase(
                "初始选中项",
                "ComboBox()\n"
                "    | properties::Items << std::vector<std::string>{\"列表\", \"网格\", \"紧凑\"}\n"
                "    | properties::SelectedIndex << 1",
                Row().spacing(12.0f).children({
                    ComboBox()
                        | properties::Items << comboOptions()
                        | properties::SelectedIndex << 1
                        | properties::MaxWidth << 200.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left,
                }),
                "由模型指定初始选中下标。"),
            demoCase(
                "禁用状态",
                "ComboBox()\n"
                "    | properties::Items << std::vector<std::string>{\"列表\", \"网格\", \"紧凑\"}\n"
                "    | properties::SelectedIndex << 0\n"
                "    | properties::Enabled << false",
                Row().spacing(12.0f).children({
                    ComboBox()
                        | properties::Items << comboOptions()
                        | properties::SelectedIndex << 0
                        | properties::MaxWidth << 200.0f
                        | properties::HorizontalAlignment << HorizontalAlignment::Left
                        | properties::Enabled << false,
                }),
                "禁用后不能展开下拉列表。"),
        };
    }
};

} // namespace gallery
