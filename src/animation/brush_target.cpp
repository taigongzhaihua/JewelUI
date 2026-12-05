#include <jewel/animation/brush_target.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <jewel/core/log.hpp>
#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

namespace jewel::anim {

namespace {

// 子通道序号：0 留给"整个画刷"，其余按字段各占一个；停靠点用区间区分颜色与偏移。
enum SubChannel : std::uint32_t {
    kTransform = 1,
    kOpacity = 2,
    kColor = 3,
    kTint = 4,
    kGradientStart = 5,
    kGradientEnd = 6,
    kBlurRadius = 7,
    kNoiseOpacity = 8,
    kStopColorBase = 0x100,
    kStopOffsetBase = 0x200,
};

// 同一次运行里同一类不支持只提示一次：动画每帧都会写，重复提示只会淹没日志。
using ReportFlag = std::shared_ptr<bool>;

void warnUnsupported(const ReportFlag& reported, const char* channel) {
    if (reported == nullptr || *reported) {
        return;
    }
    *reported = true;
    log(LogLevel::Warning, std::string("BrushTarget: 当前画刷类型不支持 ") + channel +
                                " 子通道，动画按 no-op 处理。");
}

const std::vector<GradientStop>* stopsOf(const Brush& brush) noexcept {
    switch (brush.type()) {
    case BrushType::Linear:
        return &brush.asLinearGradient()->stops;
    case BrushType::Radial:
        return &brush.asRadialGradient()->stops;
    case BrushType::Sweep:
        return &brush.asSweepGradient()->stops;
    case BrushType::Solid:
    case BrushType::Image:
    case BrushType::Blur:
    case BrushType::Acrylic:
    case BrushType::None:
        break;
    }
    return nullptr;
}

void writeStop(Brush& brush, std::size_t index, const std::optional<Color>& color,
               const std::optional<float>& offset) {
    switch (brush.type()) {
    case BrushType::Linear: {
        LinearGradientBrush gradient = *brush.asLinearGradient();
        if (color.has_value()) {
            gradient.stops[index].color = *color;
        }
        if (offset.has_value()) {
            gradient.stops[index].offset = std::clamp(*offset, 0.0f, 1.0f);
        }
        brush = gradient;
        break;
    }
    case BrushType::Radial: {
        RadialGradientBrush gradient = *brush.asRadialGradient();
        if (color.has_value()) {
            gradient.stops[index].color = *color;
        }
        if (offset.has_value()) {
            gradient.stops[index].offset = std::clamp(*offset, 0.0f, 1.0f);
        }
        brush = gradient;
        break;
    }
    case BrushType::Sweep: {
        SweepGradientBrush gradient = *brush.asSweepGradient();
        if (color.has_value()) {
            gradient.stops[index].color = *color;
        }
        // 扫掠渐变没有停靠点偏移，调用方已在 `stopOffset()` 里拒绝这条路径。
        brush = gradient;
        break;
    }
    case BrushType::Solid:
    case BrushType::Image:
    case BrushType::Blur:
    case BrushType::Acrylic:
    case BrushType::None:
        break;
    }
}

} // namespace

BrushTarget::BrushTarget(PropertyTarget<Brush> target) : target_(std::move(target)) {}

PropertyTarget<Transform2D> BrushTarget::transform() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<Transform2D>(
        kTransform, [](const Brush& brush) {
            return brush.brushTransform().value_or(Transform2D::identity());
        },
        [reported](Brush& brush, const Transform2D& value) {
            if (!brush.brushTransform().has_value()) {
                warnUnsupported(reported, "transform");
                return;
            }
            brush = brush.withTransform(value);
        });
}

PropertyTarget<float> BrushTarget::opacity() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<float>(
        kOpacity, [](const Brush& brush) { return brush.opacity(); },
        [reported](Brush& brush, float value) {
            if (brush.isNone()) {
                warnUnsupported(reported, "opacity");
                return;
            }
            brush = brush.withOpacityValue(std::clamp(value, 0.0f, 1.0f));
        });
}

PropertyTarget<Color> BrushTarget::color() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<Color>(
        kColor,
        [](const Brush& brush) {
            return brush.asSolid() != nullptr ? brush.asSolid()->color : Color{};
        },
        [reported](Brush& brush, const Color& value) {
            if (brush.asSolid() == nullptr) {
                warnUnsupported(reported, "color");
                return;
            }
            const float opacity = brush.opacity();
            brush = static_cast<Brush>(SolidBrush{value}).withOpacityValue(opacity);
        });
}

PropertyTarget<Color> BrushTarget::tint() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<Color>(
        kTint,
        [](const Brush& brush) {
            if (const ImageBrush* image = brush.asImage()) {
                return image->tint.flatColor().value_or(Color{1.0f, 1.0f, 1.0f, 1.0f});
            }
            if (const AcrylicBrush* acrylic = brush.asAcrylic()) {
                return acrylic->tint;
            }
            return Color{1.0f, 1.0f, 1.0f, 1.0f};
        },
        [reported](Brush& brush, const Color& value) {
            if (const ImageBrush* image = brush.asImage()) {
                ImageBrush copy = *image;
                copy.tint = SolidBrush{value};
                brush = copy;
                return;
            }
            if (const AcrylicBrush* acrylic = brush.asAcrylic()) {
                AcrylicBrush copy = *acrylic;
                copy.tint = value;
                brush = copy;
                return;
            }
            warnUnsupported(reported, "tint");
        });
}

PropertyTarget<Point> BrushTarget::gradientStart() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<Point>(
        kGradientStart,
        [](const Brush& brush) {
            const LinearGradientBrush* linear = brush.asLinearGradient();
            return linear != nullptr ? linear->start : Point{};
        },
        [reported](Brush& brush, const Point& value) {
            const LinearGradientBrush* linear = brush.asLinearGradient();
            if (linear == nullptr) {
                warnUnsupported(reported, "gradientStart");
                return;
            }
            LinearGradientBrush copy = *linear;
            copy.start = value;
            brush = copy;
        });
}

PropertyTarget<Point> BrushTarget::gradientEnd() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<Point>(
        kGradientEnd,
        [](const Brush& brush) {
            const LinearGradientBrush* linear = brush.asLinearGradient();
            return linear != nullptr ? linear->end : Point{};
        },
        [reported](Brush& brush, const Point& value) {
            const LinearGradientBrush* linear = brush.asLinearGradient();
            if (linear == nullptr) {
                warnUnsupported(reported, "gradientEnd");
                return;
            }
            LinearGradientBrush copy = *linear;
            copy.end = value;
            brush = copy;
        });
}

PropertyTarget<Color> BrushTarget::stopColor(std::size_t index) const {
    const ReportFlag reported = std::make_shared<bool>(false);
    const auto sub = static_cast<std::uint32_t>(kStopColorBase + index);
    return target_.sub<Color>(
        sub,
        [index](const Brush& brush) {
            const std::vector<GradientStop>* stops = stopsOf(brush);
            return stops != nullptr && index < stops->size() ? (*stops)[index].color : Color{};
        },
        [reported, index](Brush& brush, const Color& value) {
            const std::vector<GradientStop>* stops = stopsOf(brush);
            if (stops == nullptr || index >= stops->size()) {
                warnUnsupported(reported, "stopColor");
                return;
            }
            writeStop(brush, index, value, std::nullopt);
        });
}

PropertyTarget<float> BrushTarget::stopOffset(std::size_t index) const {
    const ReportFlag reported = std::make_shared<bool>(false);
    const auto sub = static_cast<std::uint32_t>(kStopOffsetBase + index);
    return target_.sub<float>(
        sub,
        [index](const Brush& brush) {
            const std::vector<GradientStop>* stops = stopsOf(brush);
            return stops != nullptr && index < stops->size() ? (*stops)[index].offset : 0.0f;
        },
        [reported, index](Brush& brush, float value) {
            const std::vector<GradientStop>* stops = stopsOf(brush);
            if (stops == nullptr || index >= stops->size() ||
                brush.type() == BrushType::Sweep) {
                warnUnsupported(reported, "stopOffset");
                return;
            }
            writeStop(brush, index, std::nullopt, value);
        });
}

PropertyTarget<float> BrushTarget::blurRadius() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<float>(
        kBlurRadius,
        [](const Brush& brush) {
            if (const BlurBrush* blur = brush.asBlur()) {
                return blur->radius;
            }
            if (const AcrylicBrush* acrylic = brush.asAcrylic()) {
                return acrylic->blurRadius;
            }
            return 0.0f;
        },
        [reported](Brush& brush, float value) {
            const float radius = (std::max)(value, 0.0f);
            if (const BlurBrush* blur = brush.asBlur()) {
                BlurBrush copy = *blur;
                copy.radius = radius;
                brush = copy;
                return;
            }
            if (const AcrylicBrush* acrylic = brush.asAcrylic()) {
                AcrylicBrush copy = *acrylic;
                copy.blurRadius = radius;
                brush = copy;
                return;
            }
            warnUnsupported(reported, "blurRadius");
        });
}

PropertyTarget<float> BrushTarget::noiseOpacity() const {
    const ReportFlag reported = std::make_shared<bool>(false);
    return target_.sub<float>(
        kNoiseOpacity,
        [](const Brush& brush) {
            const AcrylicBrush* acrylic = brush.asAcrylic();
            return acrylic != nullptr ? acrylic->noiseOpacity : 0.0f;
        },
        [reported](Brush& brush, float value) {
            const AcrylicBrush* acrylic = brush.asAcrylic();
            if (acrylic == nullptr) {
                warnUnsupported(reported, "noiseOpacity");
                return;
            }
            AcrylicBrush copy = *acrylic;
            copy.noiseOpacity = std::clamp(value, 0.0f, 1.0f);
            brush = copy;
        });
}

} // namespace jewel::anim
