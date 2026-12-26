#pragma once

#include <jewel/style/theme.hpp>

#include <array>
#include <string>
#include <utility>

#include "../control_page.hpp"

namespace gallery {

class ThemePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Theme",
        .group = "框架",
        .description = "展示主题快照、颜色角色、圆角、字阶与高度层级，并演示强调色、对比度与减少动效。",
        .sourcePath = "samples/control_gallery/pages/theme_page.hpp",
    };

    explicit ThemePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title("主题与令牌");
        content(exampleLayout(info, examples()));
    }

private:
    static const char* modeName(ThemeMode mode) {
        switch (mode) {
        case ThemeMode::Light:
            return "Light";
        case ThemeMode::Dark:
            return "Dark";
        case ThemeMode::System:
            return "System";
        }
        return "Unknown";
    }

    static const char* contrastName(style::ContrastLevel contrast) {
        switch (contrast) {
        case style::ContrastLevel::Standard:
            return "Standard";
        case style::ContrastLevel::Medium:
            return "Medium";
        case style::ContrastLevel::High:
            return "High";
        }
        return "Unknown";
    }

    void queueTheme(Theme theme) {
        dispatcher().post([theme = std::move(theme)] { applyGalleryTheme(theme); });
    }

    Element themeControls() {
        // 页面在挂载之前构建，`theme()` 此时返回设计包默认浅色；展示当前主题要走应用快照。
        const Theme current = Application::current().theme();
        const bool highContrast = current.contrast() == style::ContrastLevel::High;
        const bool reduced = !(current.motionScale() > 0.0f);
        return Column() | Spacing << 12.0f | Children << Elements{
            Row() | Spacing << 10.0f | Children << Elements{
                Button("浅色") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current] {
                          queueTheme(current.withMode(ThemeMode::Light));
                      },
                Button("深色") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current] {
                          queueTheme(current.withMode(ThemeMode::Dark));
                      },
                Button(highContrast ? "恢复标准对比度" : "切换高对比度") | Variant
                    << subtleButtonVariant()
                    | OnCommand << [this, current, highContrast] {
                          queueTheme(current.withContrast(highContrast
                                                              ? style::ContrastLevel::Standard
                                                              : style::ContrastLevel::High));
                      },
                Button(reduced ? "恢复动效" : "减少动效") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current, reduced] {
                          queueTheme(current.withMotionScale(reduced ? 1.0f : 0.0f));
                      },
            },
            Row() | Spacing << 8.0f | Children << Elements{
                text("强调色", Scale::BodySmall),
                Button("青玉") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current] {
                          queueTheme(current.withAccent(Color::fromHex(0x0F6D69)));
                      },
                Button("靛蓝") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current] {
                          queueTheme(current.withAccent(Color::fromHex(0x2563EB)));
                      },
                Button("紫罗兰") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current] {
                          queueTheme(current.withAccent(Color::fromHex(0x6D28D9)));
                      },
                Button("暖橙") | Variant << subtleButtonVariant()
                    | OnCommand << [this, current] {
                          queueTheme(current.withAccent(Color::fromHex(0xC2541C)));
                      },
            },
            text("当前快照：" + std::string(current.packName()) + " · " + modeName(current.mode()) +
                     " · 对比度 " + contrastName(current.contrast()) + " · 动效 ×" +
                     std::to_string(static_cast<int>(current.motionScale() * 100.0f)) + "%",
                 Scale::BodySmall),
        };
    }

    Element swatches() {
        const Theme current = Application::current().theme();
        static constexpr std::array<std::pair<style::ColorRole, const char*>, 16> roles{{
            {style::ColorRole::Primary, "Primary"},
            {style::ColorRole::OnPrimary, "OnPrimary"},
            {style::ColorRole::PrimaryContainer, "PrimaryContainer"},
            {style::ColorRole::Secondary, "Secondary"},
            {style::ColorRole::Tertiary, "Tertiary"},
            {style::ColorRole::Surface, "Surface"},
            {style::ColorRole::SurfaceContainerLow, "SurfaceContainerLow"},
            {style::ColorRole::SurfaceContainerHigh, "SurfaceContainerHigh"},
            {style::ColorRole::OnSurface, "OnSurface"},
            {style::ColorRole::OnSurfaceVariant, "OnSurfaceVariant"},
            {style::ColorRole::Outline, "Outline"},
            {style::ColorRole::OutlineVariant, "OutlineVariant"},
            {style::ColorRole::Error, "Error"},
            {style::ColorRole::ErrorContainer, "ErrorContainer"},
            {style::ColorRole::InverseSurface, "InverseSurface"},
            {style::ColorRole::InversePrimary, "InversePrimary"},
        }};
        Elements items;
        for (const auto& [role, name] : roles) {
            items.push_back(Column() | Spacing << 6.0f | MaxWidth << 136.0f | Children << Elements{
                Border() | Background << current.brush(role)
                    | BorderBrush << current.brush(style::ColorRole::OutlineVariant)
                    | BorderThickness << 1.0f
                    | properties::CornerRadii << CornerRadii::uniform(8.0f)
                    | MinWidth << 136.0f | MaxWidth << 136.0f
                    | MinHeight << 44.0f | MaxHeight << 44.0f,
                text(name, Scale::LabelMedium),
            });
        }
        return Wrap() | Spacing << 12.0f | LineSpacing << 12.0f | Children << std::move(items);
    }

    Element scales() {
        const Theme current = Application::current().theme();
        static constexpr std::array<std::pair<style::ShapeScale, const char*>, 7> shapes{{
            {style::ShapeScale::None, "None"}, {style::ShapeScale::ExtraSmall, "ExtraSmall"},
            {style::ShapeScale::Small, "Small"}, {style::ShapeScale::Medium, "Medium"},
            {style::ShapeScale::Large, "Large"}, {style::ShapeScale::ExtraLarge, "ExtraLarge"},
            {style::ShapeScale::Full, "Full"},
        }};
        Elements shapeItems;
        for (const auto& [scale, name] : shapes) {
            shapeItems.push_back(Column() | Spacing << 6.0f | MaxWidth << 64.0f | Children << Elements{
                Border() | Background << current.brush(style::ColorRole::SurfaceContainerHigh)
                    | properties::CornerRadii
                        << CornerRadii::uniform(current.cornerRadius(scale, 44.0f))
                    | MinWidth << 64.0f | MaxWidth << 64.0f
                    | MinHeight << 44.0f | MaxHeight << 44.0f,
                text(name, Scale::LabelSmall),
            });
        }
        static constexpr std::array<std::pair<Scale, const char*>, 6> typeSamples{{
            {Scale::DisplaySmall, "DisplaySmall"}, {Scale::HeadlineMedium, "HeadlineMedium"},
            {Scale::TitleMedium, "TitleMedium"}, {Scale::BodyMedium, "BodyMedium"},
            {Scale::BodySmall, "BodySmall"}, {Scale::LabelSmall, "LabelSmall"},
        }};
        Elements typeItems;
        for (const auto& [scale, name] : typeSamples) {
            typeItems.push_back(Row() | Spacing << 12.0f | Children << Elements{
                text(name, Scale::LabelSmall) | MinWidth << 124.0f,
                TextBlock("JewelUI 界面排版") | properties::TypeScale << scale,
            });
        }
        static constexpr std::array<std::pair<style::ElevationLevel, const char*>, 5>
            elevations{{
                {style::ElevationLevel::Level0, "Level0"},
                {style::ElevationLevel::Level1, "Level1"},
                {style::ElevationLevel::Level2, "Level2"},
                {style::ElevationLevel::Level3, "Level3"},
                {style::ElevationLevel::Level4, "Level4"},
            }};
        Elements elevationItems;
        for (const auto& [level, name] : elevations) {
            elevationItems.push_back(Column() | Spacing << 8.0f | MaxWidth << 74.0f | Children << Elements{
                Border() | Background << current.brush(style::ColorRole::SurfaceContainerLowest)
                    | BorderBrush << current.brush(style::ColorRole::OutlineVariant)
                    | BorderThickness << 1.0f
                    | properties::CornerRadii << CornerRadii::uniform(8.0f)
                    | Elevation << level
                    | MinWidth << 74.0f | MaxWidth << 74.0f
                    | MinHeight << 46.0f | MaxHeight << 46.0f,
                text(name, Scale::LabelSmall),
            });
        }
        return Column() | Spacing << 18.0f | Children << Elements{
            text("形状梯度", Scale::TitleMedium),
            Wrap() | Spacing << 12.0f | Children << std::move(shapeItems),
            text("字号梯度", Scale::TitleMedium),
            Column() | Spacing << 6.0f | Children << std::move(typeItems),
            text("高度层级", Scale::TitleMedium),
            Wrap() | Spacing << 20.0f | LineSpacing << 20.0f
                | Children << std::move(elevationItems),
        };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "主题控制：模式、强调色、对比度与动效",
                "Theme next = Application::current().theme()\n"
                "    .withMode(ThemeMode::Dark)\n"
                "    .withAccent(Color::fromHex(0x2563EB))\n"
                "    .withContrast(style::ContrastLevel::High)\n"
                "    .withMotionScale(0.0f);\n"
                "Application::current().setTheme(next);",
                themeControls(),
                "Theme 是不可变快照，每次 with* 都返回新值。画廊会重建外壳与当前页，让静态画刷、"
                "矢量调色板和标题栏一起刷新；减少动效把所有过渡时长缩放为 0。"),
            demoCase(
                "语义颜色角色",
                "const Theme& theme = Application::current().theme();\n"
                "Border() | Background << theme.brush(style::ColorRole::Primary)\n"
                "    | BorderBrush << theme.brush(style::ColorRole::OutlineVariant)\n"
                "    | BorderThickness << 1.0f\n"
                "    | properties::CornerRadii << CornerRadii::uniform(8.0f);",
                swatches(),
                "控件不直接硬编码颜色，而是按语义角色取色；切换浅色、深色或高对比度时同一份界面自动换配色。"),
            demoCase(
                "形状、字号与高度令牌",
                "const Theme& theme = Application::current().theme();\n"
                "TextBlock(\"标题\") | properties::TypeScale << style::TypeScale::TitleLarge;\n"
                "Border()\n"
                "    | properties::CornerRadii\n"
                "        << CornerRadii::uniform(theme.cornerRadius(style::ShapeScale::Medium))\n"
                "    | Elevation << style::ElevationLevel::Level2;",
                scales(),
                "形状、字号与阴影都来自设计包的令牌表；设计包切换时控件代码保持不变。"),
        };
    }
};

} // namespace gallery
