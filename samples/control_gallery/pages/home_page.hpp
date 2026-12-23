#pragma once

#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/controls/wrap.hpp>

#include "../catalog.hpp"

namespace gallery {

class HomePage final : public Page {
public:
    explicit HomePage(Dispatcher& dispatcher, const std::string& term = {}) : Page(dispatcher) {
        const auto query = normalizeSearch(term);
        const auto results = searchCatalog(query);
        const bool home = query.empty();
        title(home ? "首页" : "搜索结果");
        key(home ? "Home" : "Search:" + query);
        Elements sections;
        if (home) {
            sections = {
                text("JewelUI Gallery", Scale::DisplaySmall),
                text("从一个交互开始，调整参数，再把对应的 C++ 代码带回项目。", Scale::BodyLarge),
                text("入门练习", Scale::TitleLarge),
                tiles({
                    lesson<ButtonPage>("01   响应点击", "用命令更新计数器"),
                    lesson<TextBoxPage>("02   编辑文本", "观察双向绑定如何同步"),
                    lesson<SliderPage>("03   调整数值", "比较连续拖动与键盘步长"),
                }),
                text("全部控件  ·  " + std::to_string(results.size()), Scale::HeadlineSmall),
            };
        } else {
            sections = {
                text("搜索结果  ·  " + std::to_string(results.size()), Scale::HeadlineMedium),
                TextBlock("“" + query + "”") | properties::Wrapping << TextWrapping::Wrap,
                action("浏览全部控件", [this] { frame()->navigateTo<HomePage>(); })
                    | properties::HorizontalAlignment << HorizontalAlignment::Left,
            };
            if (results.empty()) {
                sections.push_back(text("没有匹配项。试试「输入」「按钮」或 Slider。", Scale::BodyLarge));
            }
        }
        for (const auto group : kGroupOrder) {
            Elements links;
            for (const auto* item : results) {
                if (item->group != group) {
                    continue;
                }
                ListItem link(std::string(item->name));
                link.content(VectorImage(pageIcon(item->name)));
                Card tile;
                tile.variant("outlined").content(
                    std::move(link) | properties::SupportingText << item->summary
                    | TooltipService::Text << item->description
                    | properties::OnCommand << [this, item] { item->navigate(*frame()); });
                links.push_back(std::move(tile) | properties::MinWidth << 280.0f
                                                | properties::MaxWidth << 280.0f);
            }
            if (!links.empty()) {
                sections.push_back(text(std::string(group) + "  ·  " + std::to_string(links.size()),
                                        Scale::TitleMedium));
                sections.push_back(tiles(std::move(links)));
            }
        }
        sections.push_back(action("在 GitHub 查看 JewelUI", [] {
            openExternalUrl("https://github.com/taigongzhaihua/JewelUI");
        }) | properties::HorizontalAlignment << HorizontalAlignment::Left);
        content(ScrollViewer().horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
            .content(Column().spacing(16.0f).padding(Thickness::all(24.0f)).children(std::move(sections))));
    }

private:
    static Element tiles(Elements items) {
        return Wrap() | properties::Spacing << 12.0f | properties::LineSpacing << 12.0f
            | properties::Children << std::move(items);
    }

    template <class T>
    Element lesson(std::string heading, std::string goal) {
        return Card() | properties::Variant << "filled"
            | properties::MinWidth << 204.0f | properties::MaxWidth << 204.0f
            | properties::Padding << Thickness::all(16.0f)
            | properties::Children << Elements{Column().spacing(10.0f).children({
                Dock().children({
                    VectorImage(pageIcon(T::info.name)) | Dock::Side << DockSide::Right
                        | properties::MaxWidth << 24.0f | properties::MaxHeight << 24.0f,
                    text(std::move(heading), Scale::TitleMedium) | Dock::Side << DockSide::Fill,
                }),
                text(std::move(goal), Scale::BodyMedium),
                action(std::string(T::info.name) + "  →", [this] { frame()->navigateTo<T>(); })
                    | properties::HorizontalAlignment << HorizontalAlignment::Left,
            })};
    }
};

} // namespace gallery
