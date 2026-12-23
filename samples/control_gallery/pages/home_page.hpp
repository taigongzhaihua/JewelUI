#pragma once

#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/properties.hpp>

#include "../catalog.hpp"

namespace gallery {
inline std::string fold(std::string value) {
    for (auto& ch : value) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return value;
}

class HomePage final : public Page {
public:
    explicit HomePage(Dispatcher& dispatcher, const std::string& term = {}) : Page(dispatcher) {
        title("首页");
        key(term.empty() ? "Home" : "Search:" + term);
        std::vector<Element> rows{
            text(term.empty() ? "JewelUI Gallery" : "搜索结果 · " + term, Scale::HeadlineMedium),
            text("选择控件查看不同形态的交互示例与对应 C++ 代码。", Scale::BodyMedium),
            action("GitHub 仓库", [] {
                openExternalUrl("https://github.com/taigongzhaihua/JewelUI");
            }) | properties::HorizontalAlignment << HorizontalAlignment::Left,
        };
        std::vector<Element> links;
        std::string_view group;
        const auto flush = [&] {
            if (!links.empty()) {
                rows.push_back(Wrap().spacing(10.0f).lineSpacing(10.0f).children(std::move(links)));
                links.clear();
            }
        };
        for (const auto& entry : catalog) {
            if (fold(std::string(entry.name) + entry.group + entry.description).find(term) ==
                std::string::npos) {
                continue;
            }
            if (group != entry.group) {
                flush();
                group = entry.group;
                rows.push_back(text(entry.group, Scale::TitleMedium));
            }
            links.push_back(action(std::string(entry.name), [this, &entry] {
                                entry.navigate(*frame());
                            }) | TooltipService::Text << std::string(entry.description));
        }
        flush();
        if (group.empty()) {
            rows.push_back(text("没有匹配的控件。试试 Button 或「布局」。", Scale::BodyMedium));
        }
        content(ScrollViewer()
                    .horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
                    .content(Column()
                                 .spacing(16.0f)
                                 .padding(Thickness::all(24.0f))
                                 .children(std::move(rows))));
    }
};

} // namespace gallery
