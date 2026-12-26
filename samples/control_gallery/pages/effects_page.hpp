#pragma once

#include <jewel/core/computed.hpp>
#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/ui/controls/slider.hpp>

#include <array>
#include <cstdint>
#include <string>

#include "../control_page.hpp"

namespace gallery {

class EffectsPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Effects",
        .group = "框架",
        .description = "演示线性/径向/镜像渐变、BlurBrush、AcrylicBrush、SDF 阴影与合成层效果。",
        .sourcePath = "samples/control_gallery/pages/effects_page.hpp",
    };

    explicit EffectsPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title("图形材质");
        content(exampleLayout(info, examples()));
    }

private:
    Property<float> blurRadius_{18.0f};
    Property<float> noiseOpacity_{0.04f};
    Computed<Brush> acrylicBrush_{computed([this]() -> Brush {
        AcrylicBrush acrylic;
        acrylic.tint =
            Application::current().theme().color(style::ColorRole::SurfaceContainerLowest).withAlpha(0.48f);
        acrylic.blurRadius = blurRadius_.get();
        acrylic.noiseOpacity = noiseOpacity_.get();
        acrylic.noiseScale = 1.0f;
        acrylic.luminosity = 0.03f;
        acrylic.saturation = 1.05f;
        acrylic.edge = EdgeMode::Clamp;
        return acrylic;
    })};

    static Element gradientSwatch(const char* name, Brush brush) {
        return Column() | Spacing << 6.0f | MaxWidth << 148.0f | Children << Elements{
            Border() | Background << std::move(brush)
                | properties::CornerRadii << CornerRadii::uniform(10.0f)
                | MinWidth << 148.0f | MaxWidth << 148.0f
                | MinHeight << 84.0f | MaxHeight << 84.0f,
            text(name, Scale::LabelMedium),
        };
    }

    Element gradientsPreview() {
        const Theme& current = Application::current().theme();
        LinearGradientBrush linear;
        linear.start = {0.0f, 0.0f};
        linear.end = {1.0f, 1.0f};
        linear.stops = {{0.0f, current.color(style::ColorRole::Primary)},
                        {0.55f, current.color(style::ColorRole::Secondary)},
                        {1.0f, current.color(style::ColorRole::Tertiary)}};
        linear.interpolation = GradientInterpolation::Oklab;

        RadialGradientBrush radial;
        radial.center = {0.36f, 0.32f};
        radial.radius = {0.72f, 0.72f};
        radial.stops = {{0.0f, current.color(style::ColorRole::SurfaceContainerLowest)},
                        {0.42f, current.color(style::ColorRole::Primary)},
                        {1.0f, current.color(style::ColorRole::InverseSurface)}};
        radial.interpolation = GradientInterpolation::Oklab;

        LinearGradientBrush mirror;
        mirror.start = {0.0f, 0.0f};
        mirror.end = {0.5f, 0.0f};
        mirror.stops = {{0.0f, current.color(style::ColorRole::Primary)},
                        {1.0f, current.color(style::ColorRole::Tertiary)}};
        mirror.spread = GradientSpread::Mirror;
        mirror.interpolation = GradientInterpolation::Oklab;

        return Wrap() | Spacing << 12.0f | Children << Elements{
            gradientSwatch("LinearGradient（Oklab）", Brush{linear}),
            gradientSwatch("RadialGradient", Brush{radial}),
            gradientSwatch("Linear · Mirror", Brush{mirror}),
        };
    }

    Element materialsPreview() {
        LinearGradientBrush backdrop;
        backdrop.start = {0.0f, 0.0f};
        backdrop.end = {0.75f, 1.0f};
        backdrop.stops = {{0.0f, Color::fromHex(0x0B1020)}, {1.0f, Color::fromHex(0x1B2A4A)}};
        static constexpr std::array<std::uint32_t, 6> palette{
            0xFF7C5CFF, 0xFF3D6BFF, 0xFF35C4A0, 0xFFFFB347, 0xFFFF5C8A, 0xFF62E0FF};
        Elements bars;
        for (std::size_t index = 0; index < 9; ++index) {
            bars.push_back(Border()
                | Background << SolidBrush{Color::fromArgb(palette[index % palette.size()])}
                | properties::CornerRadii << CornerRadii::uniform(8.0f)
                | MinWidth << 42.0f | MaxWidth << 42.0f
                | MinHeight << 118.0f | MaxHeight << 118.0f);
        }
        Element overlayBackdrop = Border()
            | Background << Brush{backdrop}
            | properties::CornerRadii << CornerRadii::uniform(12.0f)
            | MinHeight << 200.0f | MaxHeight << 200.0f;
        Element stripes = Row() | Spacing << 8.0f
            | Padding << jewel::Thickness{12.0f, 0.0f, 12.0f, 0.0f}
            | properties::HorizontalAlignment << HorizontalAlignment::Center
            | properties::VerticalAlignment << VerticalAlignment::Center
            | Children << std::move(bars);
        Element blurPanel = Border() | Background << BlurBrush{16.0f}
            | properties::CornerRadii << CornerRadii::uniform(16.0f)
            | Padding << Thickness::all(12.0f)
            | MinWidth << 150.0f | MinHeight << 104.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left
            | properties::VerticalAlignment << VerticalAlignment::Center
            | Margin << jewel::Thickness{24.0f, 0.0f, 0.0f, 0.0f}
            | Children << Elements{text("BlurBrush 16", Scale::LabelMedium)};
        Element acrylicPanel = Border() | Background << bind(acrylicBrush_)
            | properties::CornerRadii << CornerRadii::uniform(16.0f)
            | Padding << Thickness::all(12.0f)
            | MinWidth << 170.0f | MinHeight << 108.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Right
            | properties::VerticalAlignment << VerticalAlignment::Center
            | Margin << jewel::Thickness{0.0f, 0.0f, 24.0f, 0.0f}
            | Children << Elements{text("AcrylicBrush", Scale::LabelMedium)};
        return Column() | Spacing << 12.0f | Children << Elements{
            Stack() | Children << Elements{std::move(overlayBackdrop), std::move(stripes),
                                           std::move(blurPanel), std::move(acrylicPanel)},
            Row() | Spacing << 12.0f | Children << Elements{
                text("模糊半径", Scale::BodySmall) | MinWidth << 72.0f,
                Slider() | MinWidth << 200.0f | MaxWidth << 200.0f | Minimum << 0.0f
                    | Maximum << 40.0f | properties::Step << 2.0f | Value << bindTwoWay(blurRadius_),
                text(bind(blurRadius_).map([](float value) {
                         return std::to_string(static_cast<int>(value)) + " DIP";
                     }),
                     Scale::BodySmall) | MinWidth << 64.0f,
                text("噪点", Scale::BodySmall) | MinWidth << 44.0f,
                Slider() | MinWidth << 160.0f | MaxWidth << 160.0f | Minimum << 0.0f
                    | Maximum << 0.12f | properties::Step << 0.01f | Value << bindTwoWay(noiseOpacity_),
                text(bind(noiseOpacity_).map([](float value) {
                         return std::to_string(static_cast<int>(value * 100.0f)) + "%";
                     }),
                     Scale::BodySmall) | MinWidth << 40.0f,
            },
            TextBlock("背景是一排高饱和色条；BlurBrush 只模糊形状下方的条纹，AcrylicBrush 再叠半透明色调与单像素噪点。"
                      "拖动滑杆改变亚克力的模糊半径与噪点强度。")
                | Wrapping << TextWrapping::Wrap
                | properties::TypeScale << Scale::BodySmall,
        };
    }

    Element shadowsPreview() {
        const Theme& current = Application::current().theme();
        static constexpr std::array<std::pair<style::ElevationLevel, const char*>, 4> levels{{
            {style::ElevationLevel::Level1, "Level1"},
            {style::ElevationLevel::Level2, "Level2"},
            {style::ElevationLevel::Level3, "Level3"},
            {style::ElevationLevel::Level4, "Level4"},
        }};
        Elements items;
        for (const auto& [level, name] : levels) {
            items.push_back(Column() | Spacing << 10.0f | MaxWidth << 130.0f | Children << Elements{
                Border() | Background << current.brush(style::ColorRole::SurfaceContainerLowest)
                    | properties::CornerRadii << CornerRadii::uniform(12.0f)
                    | Elevation << level
                    | MinWidth << 130.0f | MaxWidth << 130.0f
                    | MinHeight << 64.0f | MaxHeight << 64.0f
                    | Padding << Thickness::all(12.0f)
                    | Children << Elements{text(name, Scale::LabelMedium)},
                text("单层中性冷墨阴影", Scale::LabelSmall),
            });
        }
        return Wrap() | Spacing << 24.0f | LineSpacing << 20.0f | Children << std::move(items);
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "线性、径向与镜像渐变",
                "const Theme& theme = Application::current().theme();\n"
                "LinearGradientBrush linear;\n"
                "linear.start = {0.0f, 0.0f};\n"
                "linear.end = {1.0f, 1.0f};\n"
                "linear.stops = {{0.0f, theme.color(style::ColorRole::Primary)},\n"
                "                {1.0f, theme.color(style::ColorRole::Tertiary)}};\n"
                "linear.interpolation = GradientInterpolation::Oklab;\n"
                "Border() | Background << Brush{linear}\n"
                "    | properties::CornerRadii << CornerRadii::uniform(10.0f);\n"
                "// 线性渐变还可设置 spread = GradientSpread::Mirror 镜像延展",
                gradientsPreview(),
                "渐变画刷直接作为 Background 使用；Oklab 插值让中间色更均匀，不出现灰带；"
                "Mirror 延展把停靠点镜像重复，得到对称的色带。"),
            demoCase(
                "BlurBrush 与 AcrylicBrush",
                "const Theme& theme = Application::current().theme();\n"
                "Property<float> blurRadius{18.0f};\n"
                "Property<float> noiseOpacity{0.04f};\n"
                "Computed<Brush> acrylicBrush = computed([&]() -> Brush {\n"
                "    AcrylicBrush acrylic;\n"
                "    acrylic.tint =\n"
                "        theme.color(style::ColorRole::SurfaceContainerLowest).withAlpha(0.48f);\n"
                "    acrylic.blurRadius = blurRadius.get();\n"
                "    acrylic.noiseOpacity = noiseOpacity.get();\n"
                "    acrylic.luminosity = 0.03f;\n"
                "    return acrylic;\n"
                "});\n"
                "Border() | Background << bind(acrylicBrush)\n"
                "    | properties::CornerRadii << CornerRadii::uniform(16.0f);",
                materialsPreview(),
                "两个背景画刷都走合成器背景模糊组，只采样同一场景内已绘制在下方的内容，按形状圆角遮罩裁回。"),
            demoCase(
                "高度层级与 SDF 阴影",
                "const Theme& theme = Application::current().theme();\n"
                "Border() | Background << theme.brush(style::ColorRole::SurfaceContainerLowest)\n"
                "    | properties::CornerRadii << CornerRadii::uniform(12.0f)\n"
                "    | Elevation << style::ElevationLevel::Level3;",
                shadowsPreview(),
                "阴影由形状距离场直接生成，每层只有一张中性冷墨阴影，不叠彩色环境光。"),
        };
    }
};

} // namespace gallery
