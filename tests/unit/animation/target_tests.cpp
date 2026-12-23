// 动画目标（设计 05 §11.3、§11.5，S6.2）：属性目标、画刷子通道与图形插值。
//
// 目标直接用真实控件与属性键构造，因此"动画写入是否真的落到属性上"是端到端校验的。

#include <catch_amalgamated.hpp>

#include <jewel/animation/brush_target.hpp>
#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/options.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/widget.hpp>

#include <chrono>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

using jewel::anim::AnimationOptions;
using jewel::anim::BrushTarget;
using jewel::anim::ChannelId;
using jewel::anim::Duration;
using jewel::anim::Lerp;
using jewel::anim::PropertyTarget;
using jewel::Brush;
using jewel::Color;
using jewel::Control;
using jewel::Dispatcher;
using jewel::Point;
using jewel::Ref;
using jewel::Transform2D;

// 非枚举的离散值：只有几个固定取值，靠特化 `IsDiscreteValue` 声明自己的类别。
struct Alignment {
    int horizontal = 0;
    int vertical = 0;
    friend bool operator==(const Alignment&, const Alignment&) = default;
};

// 离散值的常见形态：组内取值固定且互斥的枚举。
enum class Phase { Idle, Ready };

namespace jewel::anim {
template <>
struct IsDiscreteValue<Alignment> : std::true_type {};
} // namespace jewel::anim

namespace {

// 只带一个属性键的最小控件：目标测试不需要布局与绘制。
class Probe final : public Control {
public:
    explicit Probe(Dispatcher& dispatcher) : Control(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return jewel::TypeId(&s_type); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    float amount() const noexcept { return amount_; }

    // 属性键要取访问器的地址，因此访问器先声明，键后声明。
private:
    void writeAmount(float value) {
        amount_ = value;
        invalidatePaint();
    }

    float amountValue() const { return amount_; }

public:
    static inline const jewel::PropertyDescriptor<float> AmountProperty =
        jewel::detail::makeProperty<float, Probe, &Probe::writeAmount, &Probe::amountValue>(
            "Probe.Amount", jewel::Invalidation::Paint);

private:
    static inline const char s_type = 0;

    float amount_ = 0.0f;
};

jewel::LinearGradientBrush linearBrush() {
    jewel::LinearGradientBrush gradient;
    gradient.start = Point{0.0f, 0.0f};
    gradient.end = Point{1.0f, 0.0f};
    gradient.stops = {jewel::GradientStop{0.0f, Color::fromArgb(0xFFFF0000)},
                      jewel::GradientStop{1.0f, Color::fromArgb(0xFF0000FF)}};
    return gradient;
}

Brush brushOf(const jewel::LinearGradientBrush& gradient) {
    return static_cast<Brush>(gradient);
}

} // namespace

TEST_CASE("A target reads and writes through callbacks", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));

    const PropertyTarget<float> target = (*probe)[Probe::AmountProperty];
    CHECK(target.isValid());
    CHECK(target.channel().owner == probe.get());
    CHECK(target.channel().property == &Probe::AmountProperty);
    CHECK(target.channel().sub == 0);

    CHECK(target.current() == 0.0f);
    target.write(0.25f);
    CHECK(probe->amount() == 0.25f);
    CHECK(target.current() == 0.25f);

    // 空目标是 no-op：没有控件也不会崩。
    const PropertyTarget<float> empty;
    CHECK_FALSE(empty.isValid());
    CHECK(empty.current() == 0.0f);
    empty.write(1.0f);

    // 只读目标能读不能写。
    const Probe& readOnly = *probe;
    const PropertyTarget<float> readonlyTarget = (&readOnly)->propertyTarget(Probe::AmountProperty);
    CHECK(readonlyTarget.current() == 0.25f);
    CHECK_FALSE(readonlyTarget.isValid());
}

TEST_CASE("A sub channel patches the whole value", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    const PropertyTarget<float> root = (*probe)[Probe::AmountProperty];

    struct Pair {
        float left = 0.0f;
        float right = 0.0f;
    };
    // 用一个临时的 Pair 属性模拟"子通道"：这里直接验证 sub() 的读改写语义。
    Pair storage{1.0f, 2.0f};
    const PropertyTarget<Pair> pairTarget(
        [&storage] { return storage; }, [&storage](const Pair& value) { storage = value; }, {});

    const PropertyTarget<float> left =
        pairTarget.sub<float>(1, [](const Pair& value) { return value.left; },
                              [](Pair& value, float next) { value.left = next; });
    const PropertyTarget<float> right =
        pairTarget.sub<float>(2, [](const Pair& value) { return value.right; },
                              [](Pair& value, float next) { value.right = next; });
    CHECK(left.channel().sub == 1);
    CHECK(right.channel().sub == 2);
    CHECK(left.channel() != right.channel());

    left.write(10.0f);
    CHECK(storage.left == 10.0f);
    CHECK(storage.right == 2.0f);
    right.write(20.0f);
    // 写右子通道不会把左子通道刚写的值冲掉。
    CHECK(storage.left == 10.0f);
    CHECK(storage.right == 20.0f);
    CHECK(left.current() == 10.0f);

    // 父目标为空时子目标也写不动。
    const PropertyTarget<Pair> emptyParent;
    emptyParent.sub<float>(1, [](const Pair& value) { return value.left; },
                           [](Pair& value, float next) { value.left = next; })
        .write(5.0f);
    CHECK(storage.left == 10.0f);
}

TEST_CASE("A tween writes its values onto the property", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    probe->setProperty(Probe::AmountProperty, 2.0f);

    // 不写起点：起点取自创建时的当前值。
    const jewel::anim::Animation animation =
        jewel::anim::tween((*probe)[Probe::AmountProperty], 12.0f, 100ms);
    animation.sample(0ms);
    CHECK(probe->amount() == Catch::Approx(2.0f));
    animation.sample(50ms);
    CHECK(probe->amount() == Catch::Approx(7.0f));
    // 默认不填充：走完之后不再写目标，属性停在最后一次写入的取值上。
    animation.sample(1000ms);
    CHECK(probe->amount() == Catch::Approx(7.0f));

    // 回退把创建时记录的起点写回去。
    probe->setProperty(Probe::AmountProperty, 5.0f);
    animation.restore();
    CHECK(probe->amount() == Catch::Approx(2.0f));

    // 显式起点到终点。
    const jewel::anim::Animation explicitStart =
        jewel::anim::tween((*probe)[Probe::AmountProperty], 0.0f, 10.0f, 100ms, jewel::anim::OutCubic);
    explicitStart.sample(50ms);
    CHECK(probe->amount() > 8.0f);

    // 关键帧写入第一帧作为回退值。
    probe->setProperty(Probe::AmountProperty, 0.0f);
    const jewel::anim::Animation framed = jewel::anim::keyframes(
        (*probe)[Probe::AmountProperty],
        {jewel::anim::Keyframe<float>{0ms, 4.0f}, jewel::anim::Keyframe<float>{100ms, 8.0f}});
    framed.sample(50ms);
    CHECK(probe->amount() == Catch::Approx(6.0f));
    framed.restore();
    CHECK(probe->amount() == Catch::Approx(4.0f));
}

TEST_CASE("Animation channels come from their targets", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));

    const jewel::anim::Animation group = jewel::anim::parallel(
        jewel::anim::tween((*probe)[Probe::AmountProperty], 1.0f, 100ms),
        jewel::anim::animate(jewel::anim::Timeline{.duration = 50ms}, jewel::anim::Linear, nullptr));
    const std::vector<ChannelId> channels = group.channels();
    REQUIRE(channels.size() == 1);
    CHECK(channels[0].owner == probe.get());
    CHECK(channels[0].property == &Probe::AmountProperty);

    // 没有目标的手写叶子不参与替换。
    CHECK(jewel::anim::animate(jewel::anim::Timeline{.duration = 10ms}, jewel::anim::Linear, nullptr)
              .channels()
              .empty());
}

TEST_CASE("Brush sub channels patch one field at a time", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));
    probe->setProperty(Control::BackgroundProperty, brushOf(linearBrush()));

    const BrushTarget target = jewel::anim::brushTarget((*probe)[Control::BackgroundProperty]);
    CHECK(target.base().channel().sub == 0);

    // 变换：绝对写入，读回来就是刚写的值（不会累乘）。
    const PropertyTarget<Transform2D> transform = target.transform();
    CHECK(transform.channel().sub != 0);
    transform.write(Transform2D::translation(Point{3.0f, 4.0f}));
    const std::optional<Transform2D> applied =
        probe->getProperty(Control::BackgroundProperty).brushTransform();
    REQUIRE(applied.has_value());
    CHECK(applied->dx == 3.0f);
    CHECK(applied->dy == 4.0f);
    CHECK(transform.current().dx == 3.0f);

    // 不透明度：写 0 再写 1 能恢复，说明是替换而不是相乘。
    const PropertyTarget<float> opacity = target.opacity();
    opacity.write(0.0f);
    CHECK(probe->getProperty(Control::BackgroundProperty).opacity() == 0.0f);
    opacity.write(1.0f);
    CHECK(probe->getProperty(Control::BackgroundProperty).opacity() == 1.0f);

    // 停靠点：颜色与偏移各自独立。
    const jewel::LinearGradientBrush* gradient =
        probe->getProperty(Control::BackgroundProperty).asLinearGradient();
    REQUIRE(gradient != nullptr);
    REQUIRE(gradient->stops.size() == 2);

    target.stopColor(0).write(Color::fromArgb(0xFF00FF00));
    target.stopOffset(1).write(0.75f);
    const jewel::LinearGradientBrush* patched =
        probe->getProperty(Control::BackgroundProperty).asLinearGradient();
    REQUIRE(patched != nullptr);
    CHECK(patched->stops[0].color == Color::fromArgb(0xFF00FF00));
    CHECK(patched->stops[0].offset == 0.0f);
    CHECK(patched->stops[1].offset == Catch::Approx(0.75f));
    // 前面写的变换没有被停靠点写入冲掉。
    CHECK(patched->transform.dx == 3.0f);

    // 起点与终点。
    target.gradientStart().write(Point{0.25f, 0.5f});
    target.gradientEnd().write(Point{0.75f, 0.5f});
    const jewel::LinearGradientBrush* moved =
        probe->getProperty(Control::BackgroundProperty).asLinearGradient();
    REQUIRE(moved != nullptr);
    CHECK(moved->start.x == Catch::Approx(0.25f));
    CHECK(moved->end.x == Catch::Approx(0.75f));
}

TEST_CASE("Brush channels ignore unsupported brush kinds", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));

    // 纯色画刷：变换与停靠点都不支持，写入是 no-op，纯色本身保持完好。
    const Color red = Color::fromArgb(0xFFFF0000);
    probe->setProperty(Control::BackgroundProperty, static_cast<Brush>(jewel::SolidBrush{red}));
    const BrushTarget solid = jewel::anim::brushTarget((*probe)[Control::BackgroundProperty]);
    solid.transform().write(Transform2D::translation(Point{1.0f, 1.0f}));
    solid.stopColor(0).write(Color::fromArgb(0xFF00FF00));
    CHECK(probe->getProperty(Control::BackgroundProperty) == static_cast<Brush>(jewel::SolidBrush{red}));
    // 纯色支持的颜色子通道照常工作。
    solid.color().write(Color::fromArgb(0xFF0000FF));
    CHECK(probe->getProperty(Control::BackgroundProperty).asSolid()->color ==
          Color::fromArgb(0xFF0000FF));

    // 空画刷：任何子通道都不写，也不会崩。
    probe->setProperty(Control::BackgroundProperty, Brush::none());
    const BrushTarget empty = jewel::anim::brushTarget((*probe)[Control::BackgroundProperty]);
    empty.opacity().write(0.5f);
    empty.color().write(red);
    CHECK(probe->getProperty(Control::BackgroundProperty).isNone());
}

TEST_CASE("Blur and acrylic channels target their own fields", "[target]") {
    Dispatcher dispatcher;
    Ref<Probe> probe(new Probe(dispatcher));

    probe->setProperty(Control::BackgroundProperty,
                      static_cast<Brush>(jewel::BlurBrush{.radius = 8.0f}));
    const BrushTarget blur = jewel::anim::brushTarget((*probe)[Control::BackgroundProperty]);
    CHECK(blur.blurRadius().current() == 8.0f);
    blur.blurRadius().write(20.0f);
    CHECK(probe->getProperty(Control::BackgroundProperty).asBlur()->radius == 20.0f);
    // 模糊画刷没有色调。
    blur.tint().write(Color::fromArgb(0xFF00FF00));
    CHECK(probe->getProperty(Control::BackgroundProperty).asBlur()->radius == 20.0f);

    probe->setProperty(Control::BackgroundProperty,
                       static_cast<Brush>(jewel::AcrylicBrush{.tint = Color::fromArgb(0xFF112233),
                                           .blurRadius = 12.0f,
                                           .noiseOpacity = 0.05f}));
    const BrushTarget acrylic = jewel::anim::brushTarget((*probe)[Control::BackgroundProperty]);
    CHECK(acrylic.blurRadius().current() == 12.0f);
    CHECK(acrylic.noiseOpacity().current() == Catch::Approx(0.05f));
    acrylic.noiseOpacity().write(0.2f);
    acrylic.tint().write(Color::fromArgb(0xFF445566));
    acrylic.blurRadius().write(30.0f);
    const jewel::AcrylicBrush* patched = probe->getProperty(Control::BackgroundProperty).asAcrylic();
    REQUIRE(patched != nullptr);
    CHECK(patched->noiseOpacity == Catch::Approx(0.2f));
    CHECK(patched->tint == Color::fromArgb(0xFF445566));
    CHECK(patched->blurRadius == 30.0f);
}

TEST_CASE("Graphics interpolation rules follow their types", "[target]") {
    // 颜色通道本来就在线性空间，中点就是通道均值。
    const Color mixed = Lerp<Color>{}(Color{0.0f, 0.0f, 0.0f, 1.0f}, Color{1.0f, 0.5f, 0.25f, 0.0f},
                                     0.5f);
    CHECK(mixed.r == Catch::Approx(0.5f));
    CHECK(mixed.g == Catch::Approx(0.25f));
    CHECK(mixed.a == Catch::Approx(0.5f));

    const Point point = Lerp<Point>{}(Point{0.0f, 10.0f}, Point{10.0f, 20.0f}, 0.25f);
    CHECK(point.x == Catch::Approx(2.5f));
    CHECK(point.y == Catch::Approx(12.5f));

    const Transform2D transform =
        Lerp<Transform2D>{}(Transform2D::translation(Point{0.0f, 0.0f}),
                            Transform2D::translation(Point{10.0f, 20.0f}), 0.5f);
    CHECK(transform.dx == Catch::Approx(5.0f));
    CHECK(transform.dy == Catch::Approx(10.0f));

    // 同类型纯色：插值颜色并保留不透明度。
    const Brush solid =
        Lerp<Brush>{}(static_cast<Brush>(jewel::SolidBrush{Color{0.0f, 0.0f, 0.0f, 1.0f}}),
                      static_cast<Brush>(jewel::SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}}), 0.5f);
    CHECK(solid.asSolid()->color.r == Catch::Approx(0.5f));

    // 同类型渐变：停靠点逐个插值。终点取绿色而不是蓝色，避免中点两色相同而退化成纯色。
    jewel::LinearGradientBrush other = linearBrush();
    other.stops[1].color = Color::fromArgb(0xFF00FF00);
    const Brush gradient = Lerp<Brush>{}(brushOf(linearBrush()), brushOf(other), 0.5f);
    const jewel::LinearGradientBrush* stops = gradient.asLinearGradient();
    REQUIRE(stops != nullptr);
    CHECK(stops->stops.size() == 2);
    CHECK(stops->stops[0].color.r == Catch::Approx(1.0f));
    CHECK(stops->stops[1].color.g == Catch::Approx(0.5f));
    CHECK(stops->stops[1].color.b == Catch::Approx(0.5f));
    // 同一个画刷插值原样返回。
    CHECK(Lerp<Brush>{}(brushOf(linearBrush()), brushOf(linearBrush()), 0.5f) ==
          brushOf(linearBrush()));
}

TEST_CASE("Whole brush interpolation snaps across kinds", "[target]") {
    const Brush from = static_cast<Brush>(jewel::SolidBrush{Color::fromArgb(0xFFFF0000)});
    const Brush to = static_cast<Brush>(jewel::BlurBrush{.radius = 4.0f});
    CHECK(Lerp<Brush>{}(from, to, 0.25f) == from);
    CHECK(Lerp<Brush>{}(from, to, 0.75f) == to);
    // 空画刷同样按离散切换处理。
    CHECK(Lerp<Brush>{}(Brush::none(), from, 0.25f).isNone());
    CHECK(Lerp<Brush>{}(Brush::none(), from, 0.75f) == from);

    // 要纯离散切换时换插值规则，而不是换插值方式选项。
    const jewel::anim::Tween<Brush, jewel::anim::Step<Brush>> stepped{from, to, 100ms};
    CHECK(stepped.valueAt(0.99f) == from);
    CHECK(stepped.valueAt(1.0f) == to);
}

TEST_CASE("Composite and discrete values interpolate by their category", "[target]") {
    // 组合值：逐分量插值，四个边独立。
    const jewel::Thickness padding =
        Lerp<jewel::Thickness>{}(jewel::Thickness{0.0f, 2.0f, 4.0f, 6.0f},
                                 jewel::Thickness{8.0f, 10.0f, 12.0f, 14.0f}, 0.5f);
    CHECK(padding.left == Catch::Approx(4.0f));
    CHECK(padding.top == Catch::Approx(6.0f));
    CHECK(padding.right == Catch::Approx(8.0f));
    CHECK(padding.bottom == Catch::Approx(10.0f));

    const jewel::CornerRadii radii = Lerp<jewel::CornerRadii>{}(
        jewel::CornerRadii::uniform(0.0f), jewel::CornerRadii::uniform(8.0f), 0.25f);
    CHECK(radii.topLeft == Catch::Approx(2.0f));
    CHECK(radii.bottomRight == Catch::Approx(2.0f));

    // 组合值由缺省插值直接支持：不需要额外的函子。
    const jewel::anim::Tween<jewel::Thickness> paddingTrack{
        jewel::Thickness::all(0.0f), jewel::Thickness::all(16.0f), 100ms};
    CHECK(paddingTrack.valueAt(0.5f).left == Catch::Approx(8.0f));

    // 非连续值：枚举与布尔按阶跃处理，进度到 1 才跳。
    const jewel::anim::Tween<Phase> phaseTrack{Phase::Idle, Phase::Ready, 100ms};
    CHECK(phaseTrack.valueAt(0.0f) == Phase::Idle);
    CHECK(phaseTrack.valueAt(0.99f) == Phase::Idle);
    CHECK(phaseTrack.valueAt(1.0f) == Phase::Ready);

    const jewel::anim::Tween<bool> flagTrack{false, true, 100ms};
    CHECK_FALSE(flagTrack.valueAt(0.5f));
    CHECK(flagTrack.valueAt(1.0f));

    // 关键帧上的非连续值：每一段保持该帧取值，下一帧时刻才切换。
    const jewel::anim::Keyframes<Phase> phases{
        {{0ms, Phase::Idle}, {50ms, Phase::Ready}, {100ms, Phase::Idle}}};
    CHECK(phases.valueAt(0.0f) == Phase::Idle);
    CHECK(phases.valueAt(0.4f) == Phase::Idle);
    CHECK(phases.valueAt(0.5f) == Phase::Ready);
    CHECK(phases.valueAt(0.9f) == Phase::Ready);
    CHECK(phases.valueAt(1.0f) == Phase::Idle);
}

TEST_CASE("The default interpolation rule follows the value category", "[target]") {
    // 类别由值类型声明，缺省规则据此选出，调用点不必重复选择。
    static_assert(jewel::anim::IsDiscreteValue<bool>::value);
    static_assert(jewel::anim::IsDiscreteValue<Phase>::value);
    static_assert(jewel::anim::IsDiscreteValue<Alignment>::value);
    static_assert(!jewel::anim::IsDiscreteValue<float>::value);
    static_assert(!jewel::anim::IsDiscreteValue<jewel::Thickness>::value);

    static_assert(
        std::is_same_v<jewel::anim::DefaultInterpolator<Phase>, jewel::anim::Step<Phase>>);
    static_assert(std::is_same_v<jewel::anim::DefaultInterpolator<Alignment>,
                                 jewel::anim::Step<Alignment>>);
    static_assert(std::is_same_v<jewel::anim::DefaultInterpolator<float>, Lerp<float>>);
    static_assert(std::is_same_v<jewel::anim::DefaultInterpolator<jewel::Thickness>,
                                 Lerp<jewel::Thickness>>);

    // 离散的复合值同样按阶跃取值：没有中间取值，就不会出现"半个对齐方式"。
    const jewel::anim::Tween<Alignment> alignment{Alignment{0, 0}, Alignment{2, 1}, 100ms};
    CHECK(alignment.valueAt(0.9f) == Alignment{0, 0});
    CHECK(alignment.valueAt(1.0f) == Alignment{2, 1});
}

TEST_CASE("Options default to a single forward pass", "[target]") {
    const AnimationOptions options;
    CHECK(options.autoStart);
    CHECK(options.fill == jewel::anim::FillMode::None);
    CHECK(options.repeat == jewel::anim::Repeat::once());
    CHECK(options.direction == jewel::anim::PlaybackDirection::Forward);
    CHECK(options.playbackRate == 1.0f);
    CHECK(options.pauseWhenHidden);

    // `Duration` 与设计包的毫秒时长可以直接换算。
    const Duration duration = 250ms;
    CHECK(duration == std::chrono::nanoseconds{250'000'000});
}
