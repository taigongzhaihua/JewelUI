#pragma once

#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/controls/wrap.hpp>

#include "../artwork.hpp"
#include "../catalog.hpp"

namespace gallery {

class HomePage final : public jewel::Page {
public:
    explicit HomePage(Dispatcher& dispatcher, const std::string& term = {}) : jewel::Page(dispatcher) {
        const auto query = normalizeSearch(term);
        const auto results = searchCatalog(query);
        const bool home = query.empty();
        title(home ? "首页" : "搜索结果");
        key(home ? "Home" : "Search:" + query);
        Elements sections;
        if (home) {
            sections.push_back(hero());
            sections.push_back(sectionTitle("入门练习", "三步走完声明、绑定与交互", 3));
            sections.push_back(tiles({
                lesson<ButtonPage>("01   响应点击", "用命令更新计数器"),
                lesson<TextBoxPage>("02   编辑文本", "观察双向绑定如何同步"),
                lesson<SliderPage>("03   调整数值", "比较连续拖动与键盘步长"),
            }));
            sections.push_back(sectionTitle("全部示例", "控件与框架能力，从左侧导航或下方卡片进入",
                                           results.size()));
        } else {
            sections.push_back(text("搜索结果  ·  " + std::to_string(results.size()),
                                    Scale::HeadlineMedium));
            sections.push_back(TextBlock("“" + query + "”") | Wrapping
                               << TextWrapping::Wrap);
            sections.push_back(action("浏览全部示例", [this] { frame()->navigateTo<HomePage>(); })
                               | properties::HorizontalAlignment << HorizontalAlignment::Left);
            if (results.empty()) {
                sections.push_back(text("没有匹配项。试试「输入」「按钮」或 Animation。",
                                        Scale::BodyLarge));
            }
        }
        for (const auto group : kGroupOrder) {
            Elements links;
            std::size_t count = 0;
            for (const auto* item : results) {
                if (item->group != group) {
                    continue;
                }
                links.push_back(linkCard(item));
                ++count;
            }
            if (!links.empty()) {
                const bool frameworkGroup = std::string_view(group) == "框架";
                sections.push_back(sectionTitle(
                    std::string(group),
                    frameworkGroup ? "框架特性与基础设施" : "按分类浏览示例", count));
                sections.push_back(tiles(std::move(links)));
            }
        }
        sections.push_back(action("在 GitHub 查看 JewelUI", [] {
            openExternalUrl("https://github.com/taigongzhaihua/JewelUI");
        }) | properties::HorizontalAlignment << HorizontalAlignment::Left);
        content(ScrollViewer() | HorizontalScrollBarVisibility
                    << ScrollBarVisibility::Disabled
                | Content
                    << (Column() | Spacing << 20.0f
                        | Padding << Thickness::all(24.0f)
                        | Children << std::move(sections)));
    }

private:
    Element hero() const {
        const Theme& current = Application::current().theme();
        Element title = TextBlock("JewelUI Gallery")
            | properties::TypeScale << Scale::DisplaySmall
            | Wrapping << TextWrapping::Wrap;
        Element tagline = TextBlock("从一个交互开始，调整参数，再把对应的 C++ 代码带回项目。")
            | properties::TypeScale << Scale::BodyLarge
            | Wrapping << TextWrapping::Wrap;
        Element primaryAction = action("浏览全部示例  →",
                                       [this] { frame()->navigateTo<HomePage>(); })
            | jewel::as<jewel::Button> | Variant << "primary";
        Element secondaryAction = action("响应点击示例",
                                         [this] { frame()->navigateTo<ButtonPage>(); })
            | jewel::as<jewel::Button> | Variant << subtleButtonVariant();
        Element copy = Column() | Spacing << 12.0f | Children << Elements{
            TextBlock("晴空极简  ·  C++20 桌面界面") | properties::TypeScale
                << Scale::LabelLarge
                | Foreground << current.brush(style::ColorRole::Primary),
            std::move(title),
            std::move(tagline),
            Row() | Spacing << 8.0f | Children
                << Elements{std::move(primaryAction), std::move(secondaryAction)},
        };
        Element illustration =
            VectorImage(current.mode() == ThemeMode::Dark ? heroIllustrationDark()
                                                           : heroIllustration())
            | properties::Stretch << Stretch::Uniform | MinHeight << 132.0f
            | MaxHeight << 168.0f | properties::HorizontalAlignment
                << HorizontalAlignment::Center | properties::VerticalAlignment
                << VerticalAlignment::Center;
        Element content = Grid() | Columns
                << std::vector<GridLength>{GridLength::star(1.15f), GridLength::pixels(310.0f)}
            | ColumnSpacing << 16.0f
            | Children << Elements{
                  std::move(copy) | Grid::Column << 0,
                  std::move(illustration) | Grid::Column << 1,
              };
        return Card() | Variant << "raised"
            | Padding << Thickness::all(24.0f)
            | Content << std::move(content);
    }

    static Element sectionTitle(std::string heading, std::string hint, std::size_t count) {
        const Theme& current = Application::current().theme();
        return Row() | Spacing << 10.0f | Children << Elements{
            Border() | Background << current.brush(style::ColorRole::Primary)
                | properties::CornerRadii << CornerRadii::uniform(2.0f)
                | MinWidth << 4.0f | MaxWidth << 4.0f
                | MinHeight << 18.0f | MaxHeight << 18.0f
                | properties::VerticalAlignment << VerticalAlignment::Center,
            text(std::move(heading) + "  ·  " + std::to_string(count), Scale::TitleLarge),
            text(std::move(hint), Scale::BodySmall) | properties::VerticalAlignment
                << VerticalAlignment::Center,
        };
    }

    Element linkCard(const Entry* item) const {
        const Theme& current = Application::current().theme();
        Element icon = Border() | Background
                << current.brush(style::ColorRole::PrimaryContainer)
            | properties::CornerRadii << CornerRadii::uniform(10.0f)
            | MinWidth << 38.0f | MaxWidth << 38.0f
            | MinHeight << 38.0f | MaxHeight << 38.0f
            | Children << Elements{
                  VectorImage(pageIcon(item->name))
                      | Palette
                          << SvgPalette{current.color(style::ColorRole::OnPrimaryContainer)}
                      | MinWidth << 18.0f | MaxWidth << 18.0f
                      | MinHeight << 18.0f | MaxHeight << 18.0f
                      | properties::HorizontalAlignment << HorizontalAlignment::Center
                      | properties::VerticalAlignment << VerticalAlignment::Center};
        Element copy = Column() | Spacing << 2.0f | Children << Elements{
            text(std::string(item->name), Scale::TitleMedium),
            TextBlock(item->summary) | properties::TypeScale << Scale::BodySmall
                | Wrapping << TextWrapping::Wrap,
        };
        Element body = Row() | Spacing << 12.0f | Children
            << Elements{std::move(icon), std::move(copy)};
        return Card() | Variant << "filled"
            | MinWidth << 292.0f | MaxWidth << 292.0f
            | Padding << Thickness::all(14.0f)
            | TooltipService::Text << item->description
            | OnCommand << [this, item] { item->navigate(*frame()); }
            | Content << std::move(body);
    }

    static Element tiles(Elements items) {
        return Wrap() | Spacing << 12.0f | LineSpacing << 12.0f
            | Children << std::move(items);
    }

    template <class T>
    Element lesson(std::string heading, std::string goal) const {
        const Theme& current = Application::current().theme();
        Element top = Dock() | Children << Elements{
            VectorImage(pageIcon(T::info.name))
                | Palette << SvgPalette{current.color(style::ColorRole::OnSurfaceVariant)}
                | Dock::Side << DockSide::Right | MaxWidth << 24.0f
                | MaxHeight << 24.0f,
            text(std::move(heading), Scale::TitleMedium) | Dock::Side << DockSide::Fill,
        };
        Element open = TextBlock(std::string(T::info.name) + "  →")
            | properties::TypeScale << Scale::LabelLarge
            | Foreground << current.brush(style::ColorRole::Primary);
        Element body = Column() | Spacing << 10.0f | Children
            << Elements{std::move(top), text(std::move(goal), Scale::BodyMedium), std::move(open)};
        return Card() | Variant << "filled"
            | MinWidth << 216.0f | MaxWidth << 216.0f
            | Padding << Thickness::all(16.0f)
            | OnCommand << [this] { frame()->navigateTo<T>(); }
            | Content << std::move(body);
    }
};

} // namespace gallery
