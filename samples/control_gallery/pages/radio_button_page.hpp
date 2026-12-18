#pragma once

#include <jewel/ui/controls/radio_button.hpp>

#include "../control_page.hpp"

namespace gallery {

class RadioButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "RadioButton",
        .group = "选择",
        .description = "同一行中的单选按钮共用一个选择。",
        .code = "RadioButton(\"标准\")",
    };

    explicit RadioButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<std::string> density{std::string("标准")};

    Element option(std::string label) {
        return Element(RadioButton(label).checked(density.get() == label))
            .withCommand(Command([this, label] { density.set(label); }));
    }

    Computed<std::string> caption =
        computed([this] { return std::string("密度：" + density.get()); });

    Element preview() {
        return Row().spacing(16.0f).children({
            option(std::string("紧凑")),
            option(std::string("标准")),
            option(std::string("宽松")),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
