#pragma once

#include <jewel/ui/controls/segmented_button.hpp>

#include "../control_page.hpp"

namespace gallery {

class SegmentedButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "SegmentedButton",
        .group = "按钮",
        .description = "在日、周、月三个区间中单选。",
        .code = "SegmentedButton().items({\"日\", \"周\", \"月\"})",
    };

    explicit SegmentedButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Row().spacing(12.0f).children({
            Element(SegmentedButton())
                .withProperty(SegmentedButton::ItemsKey, std::vector<std::string>{"日", "周", "月"})
                .withProperty(SegmentedButton::IsSelectedIndexKey, 1),
            text("分段按钮：一个控件一个选中", Scale::BodyMedium),
        });
    }
};

} // namespace gallery
