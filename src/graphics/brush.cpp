#include <jewel/graphics/brush.hpp>

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <optional>
#include <variant>
#include <vector>

namespace jewel {

namespace {

constexpr std::size_t kHashSeed = 0x9E3779B97F4A7C15ull;

void hashCombine(std::size_t& seed, std::size_t value) noexcept {
    seed ^= value + kHashSeed + (seed << 6) + (seed >> 2);
}

void hashCombine(std::size_t& seed, float value) noexcept {
    hashCombine(seed, std::hash<float>{}(value));
}

void hashCombine(std::size_t& seed, const Color& color) noexcept {
    hashCombine(seed, color.r);
    hashCombine(seed, color.g);
    hashCombine(seed, color.b);
    hashCombine(seed, color.a);
}

void hashCombine(std::size_t& seed, const Point& point) noexcept {
    hashCombine(seed, point.x);
    hashCombine(seed, point.y);
}

void hashCombine(std::size_t& seed, const Size& size) noexcept {
    hashCombine(seed, size.width);
    hashCombine(seed, size.height);
}

void hashCombine(std::size_t& seed, const Rect& rect) noexcept {
    hashCombine(seed, rect.x);
    hashCombine(seed, rect.y);
    hashCombine(seed, rect.width);
    hashCombine(seed, rect.height);
}

void hashCombine(std::size_t& seed, const Transform2D& transform) noexcept {
    hashCombine(seed, transform.m11);
    hashCombine(seed, transform.m12);
    hashCombine(seed, transform.m21);
    hashCombine(seed, transform.m22);
    hashCombine(seed, transform.dx);
    hashCombine(seed, transform.dy);
}

template <class Enum>
void hashCombineEnum(std::size_t& seed, Enum value) noexcept {
    hashCombine(seed, static_cast<std::size_t>(value));
}

void hashCombine(std::size_t& seed, const std::vector<GradientStop>& stops) noexcept {
    hashCombine(seed, stops.size());
    for (const GradientStop& stop : stops) {
        hashCombine(seed, stop.offset);
        hashCombine(seed, stop.color);
    }
}

// 空梯度表示“不绘制”；所有色标相同的单色梯度等同于纯色画刷。
// 两者都遵循设计 02 §2.3。
std::optional<Color> uniformStopColor(const std::vector<GradientStop>& stops) noexcept {
    if (stops.empty()) {
        return std::nullopt;
    }
    const Color& first = stops.front().color;
    for (const GradientStop& stop : stops) {
        if (!(stop.color == first)) {
            return std::nullopt;
        }
    }
    return first;
}

Brush brushFromStops(std::vector<GradientStop> stops, auto makeBrush) {
    stops = normalizeGradientStops(std::move(stops));
    if (stops.empty()) {
        return Brush::none();
    }
    if (const std::optional<Color> flat = uniformStopColor(stops)) {
        return SolidBrush{*flat};
    }
    return makeBrush(std::move(stops));
}

} // namespace

struct Brush::Data {
    using Payload = std::variant<SolidBrush, LinearGradientBrush, RadialGradientBrush,
                                 SweepGradientBrush, ImageBrush, BlurBrush, AcrylicBrush>;

    Payload payload;
    float opacity = 1.0f;
};

std::vector<GradientStop> normalizeGradientStops(std::vector<GradientStop> stops) {
    for (GradientStop& stop : stops) {
        stop.offset = std::clamp(stop.offset, 0.0f, 1.0f);
    }
    std::stable_sort(stops.begin(), stops.end(),
                     [](const GradientStop& lhs, const GradientStop& rhs) {
                         return lhs.offset < rhs.offset;
                     });
    float previous = 0.0f;
    for (GradientStop& stop : stops) {
        stop.offset = std::max(stop.offset, previous);
        previous = stop.offset;
    }
    return stops;
}

Brush Brush::fromSolid(SolidBrush brush) {
    auto data = std::make_shared<Data>();
    data->payload = std::move(brush);
    return Brush{std::move(data)};
}

Brush Brush::fromLinear(LinearGradientBrush brush) {
    return brushFromStops(std::move(brush.stops), [&brush](std::vector<GradientStop> stops) {
        LinearGradientBrush concrete = brush;
        concrete.stops = std::move(stops);
        auto data = std::make_shared<Data>();
        data->payload = std::move(concrete);
        return Brush{std::move(data)};
    });
}

Brush Brush::fromRadial(RadialGradientBrush brush) {
    return brushFromStops(std::move(brush.stops), [&brush](std::vector<GradientStop> stops) {
        RadialGradientBrush concrete = brush;
        concrete.stops = std::move(stops);
        auto data = std::make_shared<Data>();
        data->payload = std::move(concrete);
        return Brush{std::move(data)};
    });
}

Brush Brush::fromSweep(SweepGradientBrush brush) {
    return brushFromStops(std::move(brush.stops), [&brush](std::vector<GradientStop> stops) {
        SweepGradientBrush concrete = brush;
        concrete.stops = std::move(stops);
        auto data = std::make_shared<Data>();
        data->payload = std::move(concrete);
        return Brush{std::move(data)};
    });
}

Brush Brush::fromImage(ImageBrush brush) {
    auto data = std::make_shared<Data>();
    data->payload = std::move(brush);
    return Brush{std::move(data)};
}

Brush Brush::fromBlur(BlurBrush brush) {
    auto data = std::make_shared<Data>();
    data->payload = std::move(brush);
    return Brush{std::move(data)};
}

Brush Brush::fromAcrylic(AcrylicBrush brush) {
    auto data = std::make_shared<Data>();
    data->payload = std::move(brush);
    return Brush{std::move(data)};
}

BrushType Brush::type() const noexcept {
    if (data_ == nullptr) {
        return BrushType::None;
    }
    switch (data_->payload.index()) {
    case 0:
        return BrushType::Solid;
    case 1:
        return BrushType::Linear;
    case 2:
        return BrushType::Radial;
    case 3:
        return BrushType::Sweep;
    case 4:
        return BrushType::Image;
    case 5:
        return BrushType::Blur;
    case 6:
        return BrushType::Acrylic;
    default:
        return BrushType::None;
    }
}

float Brush::opacity() const noexcept {
    return data_ != nullptr ? data_->opacity : 1.0f;
}

std::optional<Color> Brush::flatColor() const {
    if (data_ == nullptr) {
        return std::nullopt;
    }
    if (const auto* solid = std::get_if<SolidBrush>(&data_->payload)) {
        return solid->color;
    }
    const auto firstStop = [](const auto& gradient) -> std::optional<Color> {
        if (gradient.stops.empty()) {
            return std::nullopt;
        }
        return gradient.stops.front().color;
    };
    if (const auto* linear = std::get_if<LinearGradientBrush>(&data_->payload)) {
        return firstStop(*linear);
    }
    if (const auto* radial = std::get_if<RadialGradientBrush>(&data_->payload)) {
        return firstStop(*radial);
    }
    if (const auto* sweep = std::get_if<SweepGradientBrush>(&data_->payload)) {
        return firstStop(*sweep);
    }
    return std::nullopt;
}

Brush Brush::withOpacity(float opacity) const {
    if (data_ == nullptr || opacity == 1.0f) {
        return *this;
    }
    auto copy = std::make_shared<Data>(*data_);
    copy->opacity = std::clamp(data_->opacity * opacity, 0.0f, 1.0f);
    return Brush{std::move(copy)};
}

Brush Brush::withOpacityValue(float opacity) const {
    if (data_ == nullptr) {
        return *this;
    }
    auto copy = std::make_shared<Data>(*data_);
    copy->opacity = std::clamp(opacity, 0.0f, 1.0f);
    return Brush{std::move(copy)};
}

std::optional<Transform2D> Brush::brushTransform() const {
    if (data_ == nullptr) {
        return std::nullopt;
    }
    switch (type()) {
    case BrushType::Linear:
        return std::get<LinearGradientBrush>(data_->payload).transform;
    case BrushType::Radial:
        return std::get<RadialGradientBrush>(data_->payload).transform;
    case BrushType::Sweep:
        return std::get<SweepGradientBrush>(data_->payload).transform;
    case BrushType::Image:
        return std::get<ImageBrush>(data_->payload).transform;
    case BrushType::Solid:
    case BrushType::Blur:
    case BrushType::Acrylic:
    case BrushType::None:
        break;
    }
    return std::nullopt;
}

Brush Brush::withTransform(const Transform2D& transform) const {
    if (data_ == nullptr) {
        return *this;
    }
    auto copy = std::make_shared<Data>(*data_);
    switch (type()) {
    case BrushType::Linear: {
        LinearGradientBrush gradient = std::get<LinearGradientBrush>(data_->payload);
        gradient.transform = transform;
        copy->payload = std::move(gradient);
        break;
    }
    case BrushType::Radial: {
        RadialGradientBrush gradient = std::get<RadialGradientBrush>(data_->payload);
        gradient.transform = transform;
        copy->payload = std::move(gradient);
        break;
    }
    case BrushType::Sweep: {
        SweepGradientBrush gradient = std::get<SweepGradientBrush>(data_->payload);
        gradient.transform = transform;
        copy->payload = std::move(gradient);
        break;
    }
    case BrushType::Image: {
        ImageBrush image = std::get<ImageBrush>(data_->payload);
        image.transform = transform;
        copy->payload = std::move(image);
        break;
    }
    case BrushType::Solid:
    case BrushType::Blur:
    case BrushType::Acrylic:
    case BrushType::None:
        // 纯色与背景效果没有自己的坐标空间，替换变换没有意义。
        return *this;
    }
    return Brush{std::move(copy)};
}

Brush Brush::transformed(const Transform2D& transform) const {
    if (data_ == nullptr) {
        return *this;
    }

    auto copy = std::make_shared<Data>(*data_);
    switch (type()) {
    case BrushType::Solid:
    case BrushType::Blur:
    case BrushType::Acrylic:
    case BrushType::None:
        // 纯色与背景效果没有自己的坐标空间，因此无法应用变换。
        return *this;
    case BrushType::Linear: {
        LinearGradientBrush gradient = std::get<LinearGradientBrush>(data_->payload);
        gradient.transform = gradient.transform.then(transform);
        copy->payload = std::move(gradient);
        break;
    }
    case BrushType::Radial: {
        RadialGradientBrush gradient = std::get<RadialGradientBrush>(data_->payload);
        gradient.transform = gradient.transform.then(transform);
        copy->payload = std::move(gradient);
        break;
    }
    case BrushType::Sweep: {
        SweepGradientBrush gradient = std::get<SweepGradientBrush>(data_->payload);
        gradient.transform = gradient.transform.then(transform);
        copy->payload = std::move(gradient);
        break;
    }
    case BrushType::Image: {
        ImageBrush image = std::get<ImageBrush>(data_->payload);
        image.transform = image.transform.then(transform);
        copy->payload = std::move(image);
        break;
    }
    }
    return Brush{std::move(copy)};
}

bool Brush::hasDegenerateTransform() const noexcept {
    if (data_ == nullptr) {
        return false;
    }
    switch (type()) {
    case BrushType::Linear:
        return !std::get<LinearGradientBrush>(data_->payload).transform.isInvertible();
    case BrushType::Radial:
        return !std::get<RadialGradientBrush>(data_->payload).transform.isInvertible();
    case BrushType::Sweep:
        return !std::get<SweepGradientBrush>(data_->payload).transform.isInvertible();
    case BrushType::Image:
        return !std::get<ImageBrush>(data_->payload).transform.isInvertible();
    default:
        return false;
    }
}

const SolidBrush* Brush::asSolid() const noexcept {
    return data_ != nullptr ? std::get_if<SolidBrush>(&data_->payload) : nullptr;
}

const LinearGradientBrush* Brush::asLinearGradient() const noexcept {
    return data_ != nullptr ? std::get_if<LinearGradientBrush>(&data_->payload) : nullptr;
}

const RadialGradientBrush* Brush::asRadialGradient() const noexcept {
    return data_ != nullptr ? std::get_if<RadialGradientBrush>(&data_->payload) : nullptr;
}

const SweepGradientBrush* Brush::asSweepGradient() const noexcept {
    return data_ != nullptr ? std::get_if<SweepGradientBrush>(&data_->payload) : nullptr;
}

const ImageBrush* Brush::asImage() const noexcept {
    return data_ != nullptr ? std::get_if<ImageBrush>(&data_->payload) : nullptr;
}

const BlurBrush* Brush::asBlur() const noexcept {
    return data_ != nullptr ? std::get_if<BlurBrush>(&data_->payload) : nullptr;
}

const AcrylicBrush* Brush::asAcrylic() const noexcept {
    return data_ != nullptr ? std::get_if<AcrylicBrush>(&data_->payload) : nullptr;
}

bool operator==(const Brush& lhs, const Brush& rhs) noexcept {
    if (lhs.data_ == rhs.data_) {
        return true;
    }
    if (lhs.data_ == nullptr || rhs.data_ == nullptr) {
        return false;
    }
    return lhs.data_->opacity == rhs.data_->opacity && lhs.data_->payload == rhs.data_->payload;
}

std::size_t Brush::hash() const noexcept {
    if (data_ == nullptr) {
        return 0;
    }
    std::size_t seed = static_cast<std::size_t>(type());
    hashCombine(seed, data_->opacity);
    switch (type()) {
    case BrushType::Solid: {
        hashCombine(seed, std::get<SolidBrush>(data_->payload).color);
        break;
    }
    case BrushType::Linear: {
        const LinearGradientBrush& brush = std::get<LinearGradientBrush>(data_->payload);
        hashCombine(seed, brush.start);
        hashCombine(seed, brush.end);
        hashCombine(seed, brush.stops);
        hashCombineEnum(seed, brush.spread);
        hashCombineEnum(seed, brush.interpolation);
        hashCombine(seed, brush.transform);
        break;
    }
    case BrushType::Radial: {
        const RadialGradientBrush& brush = std::get<RadialGradientBrush>(data_->payload);
        hashCombine(seed, brush.center);
        hashCombine(seed, brush.radius);
        hashCombine(seed, brush.origin);
        hashCombine(seed, brush.stops);
        hashCombineEnum(seed, brush.spread);
        hashCombineEnum(seed, brush.interpolation);
        hashCombine(seed, brush.transform);
        break;
    }
    case BrushType::Sweep: {
        const SweepGradientBrush& brush = std::get<SweepGradientBrush>(data_->payload);
        hashCombine(seed, brush.center);
        hashCombine(seed, brush.startAngle);
        hashCombine(seed, brush.endAngle);
        hashCombine(seed, brush.stops);
        hashCombine(seed, brush.transform);
        break;
    }
    case BrushType::Image: {
        const ImageBrush& brush = std::get<ImageBrush>(data_->payload);
        hashCombine(seed, brush.image.hash());
        hashCombine(seed, brush.sourceRect);
        hashCombineEnum(seed, brush.stretch);
        hashCombineEnum(seed, brush.tile);
        hashCombineEnum(seed, brush.interpolation);
        hashCombine(seed, brush.transform);
        hashCombine(seed, brush.tint.hash());
        break;
    }
    case BrushType::Blur: {
        const BlurBrush& brush = std::get<BlurBrush>(data_->payload);
        hashCombine(seed, brush.radius);
        hashCombineEnum(seed, brush.edge);
        break;
    }
    case BrushType::Acrylic: {
        const AcrylicBrush& brush = std::get<AcrylicBrush>(data_->payload);
        hashCombine(seed, brush.tint);
        hashCombine(seed, brush.blurRadius);
        hashCombine(seed, brush.noiseOpacity);
        hashCombine(seed, brush.noiseScale);
        hashCombine(seed, brush.luminosity);
        hashCombine(seed, brush.saturation);
        hashCombineEnum(seed, brush.edge);
        break;
    }
    case BrushType::None:
        break;
    }
    return seed;
}

SolidBrush::operator Brush() const { return Brush::fromSolid(*this); }

LinearGradientBrush::operator Brush() const { return Brush::fromLinear(*this); }

RadialGradientBrush::operator Brush() const { return Brush::fromRadial(*this); }

SweepGradientBrush::operator Brush() const { return Brush::fromSweep(*this); }

BlurBrush::operator Brush() const { return Brush::fromBlur(*this); }

AcrylicBrush::operator Brush() const { return Brush::fromAcrylic(*this); }

} // namespace jewel
