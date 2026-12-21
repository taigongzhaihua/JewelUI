#pragma once

#include <jewel/ui/controls/divider.hpp>

#include "../control_page.hpp"

namespace gallery {

class DividerPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Divider",
        .group = "布局",
        .description = "比较通栏、缩进和竖向分隔线。",
        .code = "Divider().variant(\"inset\")",
    };

    explicit DividerPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Column()
            .spacing(8.0f)
            .padding(Thickness::symmetric(12.0f, 0.0f))
            .children({
            text("分隔线：通栏（贯穿父控件）/ 缩进到内容区 / 竖线", Scale::BodyMedium),
            Element(Divider()),
            Element(Divider()).withProperty(Divider::VariantKey, std::string("inset")),
            Row().spacing(12.0f).children({
                text("左栏", Scale::BodyMedium),
                Element(Divider()).withProperty(Divider::VerticalKey, true),
                text("竖线把两段文字分开", Scale::BodyMedium),
            }),
        });
    }
};

} // namespace gallery
