#pragma once

#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"

namespace gallery {

class VectorImagePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "VectorImage",
        .group = "媒体",
        .description = "查看同一矢量图标在不同尺寸下的外观。",
        .code = "VectorImage(style::standardIcon<style::StandardIcon::Home>())",
    };

    explicit VectorImagePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        std::vector<Element> icons;
        for (float size : {24.0f, 48.0f, 96.0f}) {
            icons.push_back(VectorImage(style::standardIcon<style::StandardIcon::Home>())
                                .minWidth(size)
                                .maxWidth(size)
                                .minHeight(size)
                                .maxHeight(size));
        }
        return Row().spacing(24.0f).children(std::move(icons));
    }
};

} // namespace gallery
