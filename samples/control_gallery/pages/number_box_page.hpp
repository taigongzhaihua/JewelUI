#pragma once

#include <jewel/ui/controls/number_box.hpp>

#include <sstream>

#include "../control_page.hpp"

namespace gallery {

class NumberBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "NumberBox",
        .group = "输入",
        .description = "使用箭头步进，或输入数字后按回车提交；第三只演示自动千分位。",
        .code = "NumberBox().minimum(0).maximum(10).step(1)",
    };

    explicit NumberBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<double> count{3.0};

    Computed<std::string> caption =
        computed([this] { return std::string("数量：" + numberText(count.get())); });

    static std::string numberText(double value) {
        std::ostringstream out;
        out << value;
        return out.str();
    }

    Element preview() {
        return Row().spacing(16.0f).children({
            Element(NumberBox())
                .withProperty(Widget::MinWidthKey, 160.0f)
                .withProperty(Widget::MaxWidthKey, 160.0f)
                .withProperty(NumberBox::MinimumKey, 0.0)
                .withProperty(NumberBox::MaximumKey, 10.0)
                .withProperty(NumberBox::StepKey, 1.0)
                .withBinding(NumberBox::ValueKey, bindTwoWay(count)),
            Element(NumberBox())
                .withProperty(Widget::MinWidthKey, 160.0f)
                .withProperty(Widget::MaxWidthKey, 160.0f)
                .withProperty(NumberBox::VariantKey, alternateFieldVariant())
                .withProperty(NumberBox::ValueKey, 2.5)
                .withProperty(NumberBox::PlaceholderKey, alternateFieldLabel()),
            Element(NumberBox())
                .withProperty(Widget::MinWidthKey, 180.0f)
                .withProperty(Widget::MaxWidthKey, 180.0f)
                .withProperty(NumberBox::ValueKey, 1234567.5)
                .withProperty(NumberBox::ThousandsSeparatorKey, true)
                .withProperty(NumberBox::PlaceholderKey, std::string("千分位")),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
