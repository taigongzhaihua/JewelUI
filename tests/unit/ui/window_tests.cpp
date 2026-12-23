#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/ui/application.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/control.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/popup.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/window.hpp>

#include <catch_amalgamated.hpp>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>

#include "support/ui_probes.hpp"
#include "ui/element_internal.hpp"
#include "ui/internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/render_service.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

using jewel::Application;
using jewel::ApplicationOptions;
using jewel::CommandLine;
using jewel::ContentControl;
using jewel::Control;
using jewel::ControlTemplate;
using jewel::Dispatcher;
using jewel::DispatcherObject;
using jewel::Element;
using jewel::Ref;
using jewel::TypeId;
using jewel::WeakRef;
using jewel::Widget;
using jewel::Window;
using jewel::WindowBackdrop;
using jewel::WindowCapabilities;
using jewel::WindowCornerPreference;
using jewel::WindowFeature;
using jewel::WindowMode;
using jewel::WindowOptions;
using jewel::detail::ElementAccess;
using jewel::detail::WidgetFactoryRegistry;

namespace {

// 窗口是控件，而不是单纯的原生窗口包装：这些是框架其余部分依赖的不变式。
static_assert(std::is_base_of_v<ContentControl, Window>, "Window must be a ContentControl");
static_assert(std::is_base_of_v<Control, Window>, "Window must be a Control");
static_assert(std::is_base_of_v<Widget, Window>, "Window must be a Widget");
static_assert(std::is_base_of_v<DispatcherObject, Window>, "Window must stay on the UI thread");
static_assert(!std::is_copy_constructible_v<Window>, "windows are ref counted");
static_assert(!std::is_move_constructible_v<Window>, "windows are ref counted");

// 真实控件库尚未就绪时用作窗口内容的最小控件。
class ContentProbe : public Widget {
public:
    explicit ContentProbe(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<ContentProbe>(); }

    TypeId typeId() const noexcept override { return typeTag(); }
};

struct WindowContentProbe final : Application {
    static inline bool checked = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = jewel::LogLevel::Error;
    }

    void onStart() override {
        jewel::detail::defaultWidgetRegistry().add<ContentProbe>(ContentProbe::typeTag(),
                                                                 "ContentProbe");
        window_ = Ref<Window>(new Window(WindowOptions{}));
        // 在 `show()` 之前，窗口是控件但尚未加载。
        checked = !window_->isLoaded() && window_->children().empty();

        window_->content(ElementAccess::make(ContentProbe::typeTag(), "root", 0, {}, nullptr));
        try {
            window_->show();
            checked = checked && window_->isVisible() && window_->isLoaded() &&
                      window_->children().size() == 1 &&
                      window_->children()[0]->typeId() == ContentProbe::typeTag() &&
                      window_->children()[0]->parent() == window_.get();
            // 显示窗口也会执行首轮布局：内容被拉伸到客户区大小。
            if (!window_->children().empty()) {
                const jewel::Rect windowBounds = window_->layoutBounds();
                const jewel::Rect contentBounds = window_->children()[0]->layoutBounds();
                checked = checked && windowBounds.width > 0.0f &&
                          contentBounds.width == windowBounds.width &&
                          contentBounds.height == windowBounds.height;
            }
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        window_->close();
        Application::current().requestExit(0);
    }

private:
    Ref<Window> window_;
};

} // namespace

TEST_CASE("A window is a control in the widget tree", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));

    // 窗口上同样可以使用控件身份与属性。
    CHECK(window->typeId() != TypeId{});
    // `Window::isVisible()` 报告原生窗口状态；控件侧的标志位继承自基类。
    CHECK_FALSE(window->isVisible());
    CHECK(static_cast<const Widget&>(*window).isVisible());
    CHECK_FALSE(window->isLoaded());

    const auto visual = window->visualVersion();
    window->opacity(0.5f);
    CHECK(window->opacity() == 0.5f);
    CHECK(window->visualVersion() == visual + 1);

    const auto measure = window->measureVersion();
    window->padding(jewel::Thickness::all(8.0f));
    CHECK(window->measureVersion() == measure + 1);

    // 它像其他控件一样参与布局协议。
    jewel::detail::measureWidget(*window, jewel::Size{200.0f, 100.0f});
    jewel::detail::arrangeWidget(*window, jewel::Rect{0.0f, 0.0f, 200.0f, 100.0f});
    CHECK(window->layoutBounds() == (jewel::Rect{0.0f, 0.0f, 200.0f, 100.0f}));
    CHECK(window->hitTest({10.0f, 10.0f}).target.get() == window.get());
    CHECK_FALSE(window->hitTest({500.0f, 500.0f}).inside);
}

TEST_CASE("A popup flips to whichever side has room", "[window]") {
    // 纯几何：锚点、浮层尺寸与工作区都在屏幕坐标里，不碰窗口也不碰平台。
    const jewel::Rect work{0.0f, 0.0f, 1000.0f, 800.0f};
    const jewel::Size extent{200.0f, 100.0f};
    const jewel::Rect anchor{100.0f, 100.0f, 80.0f, 30.0f};

    // 下方有地方：摆在下方，左对齐。
    const jewel::Rect below =
        jewel::placePopup(anchor, extent, work, jewel::PopupPlacement::Below, 4.0f);
    CHECK(below.x == Catch::Approx(100.0f));
    CHECK(below.y == Catch::Approx(134.0f));

    // 下方放不下：翻到上方，间距照旧。
    const jewel::Rect flipped =
        jewel::placePopup(jewel::Rect{100.0f, 720.0f, 80.0f, 30.0f}, extent, work,
                          jewel::PopupPlacement::Below, 4.0f);
    CHECK(flipped.y == Catch::Approx(720.0f - 4.0f - 100.0f));

    // 右边装不下：往左收，整块仍然留在工作区里。
    const jewel::Rect nudged =
        jewel::placePopup(jewel::Rect{950.0f, 100.0f, 40.0f, 30.0f}, extent, work,
                          jewel::PopupPlacement::Below, 4.0f);
    CHECK(nudged.x + nudged.width <= Catch::Approx(1000.0f));
    CHECK(nudged.x >= Catch::Approx(0.0f));

    // 上下都放不下：夹进工作区，顶部不能被推到屏幕外。
    const jewel::Rect squeezed =
        jewel::placePopup(jewel::Rect{100.0f, 390.0f, 80.0f, 20.0f}, jewel::Size{200.0f, 790.0f},
                          work, jewel::PopupPlacement::Below, 4.0f);
    CHECK(squeezed.y == Catch::Approx(10.0f));
    CHECK(squeezed.y + squeezed.height <= Catch::Approx(800.0f));

    // 右侧放不下就翻到左侧。
    const jewel::Rect left =
        jewel::placePopup(jewel::Rect{900.0f, 100.0f, 80.0f, 30.0f}, jewel::Size{150.0f, 80.0f},
                          work, jewel::PopupPlacement::Right, 4.0f);
    CHECK(left.x == Catch::Approx(900.0f - 4.0f - 150.0f));
}

TEST_CASE("A popup window is placed by the visual body, not by its shadow margin", "[window]") {
    // 自绘阴影的内容会在四周留一圈空白（`Widget::visualInset()`），窗口因此比看得见的
    // 本体大。摆放必须按本体算方向与夹紧，再把落点往回收一圈留白。
    const jewel::Rect work{0.0f, 0.0f, 1000.0f, 800.0f};
    const jewel::Rect anchor{100.0f, 100.0f, 80.0f, 30.0f};
    const jewel::Thickness inset = jewel::Thickness::all(16.0f);
    const jewel::Size windowExtent{200.0f, 100.0f};

    // 卡片本体（200-32 x 100-32）落在锚点下方 4 DIP 处，窗口再往外让出留白。
    const jewel::Rect below =
        jewel::placePopupWindow(anchor, windowExtent, inset, work, jewel::PopupPlacement::Below,
                                4.0f);
    CHECK(below.x == Catch::Approx(100.0f - 16.0f));
    CHECK(below.y == Catch::Approx(134.0f - 16.0f));
    CHECK(below.width == Catch::Approx(200.0f));
    CHECK(below.height == Catch::Approx(100.0f));

    // 夹紧也只看本体：贴底时本体不许出工作区，留白可以溢出（阴影本来就该画到边缘外）。
    const jewel::Rect low =
        jewel::placePopupWindow(jewel::Rect{100.0f, 760.0f, 80.0f, 20.0f}, windowExtent, inset,
                                work, jewel::PopupPlacement::Below, 4.0f);
    CHECK(low.y + 16.0f + 68.0f <= Catch::Approx(800.0f));
    CHECK(low.y + 16.0f >= Catch::Approx(0.0f));

    // 没有留白时退化成 `placePopup` 的结果。
    const jewel::Rect plain = jewel::placePopupWindow(anchor, windowExtent, jewel::Thickness{},
                                                      work, jewel::PopupPlacement::Below, 4.0f);
    CHECK(plain == jewel::placePopup(anchor, windowExtent, work, jewel::PopupPlacement::Below,
                                     4.0f));
}

TEST_CASE("A transparent window clears to nothing at all", "[window]") {
    // 分层窗口的底色必须是全零：RGB 留着任何分量都会被系统当成"要加上的光"，
    // 浮层外围于是出现一圈发白的光晕，内容里的阴影也会变亮。
    const jewel::Color surface = jewel::Color::fromHex(0xFEF7FF);

    const jewel::render::ClearColor opaque = jewel::detail::clearColorFor(surface, false);
    CHECK(opaque.r == Catch::Approx(surface.r));
    CHECK(opaque.g == Catch::Approx(surface.g));
    CHECK(opaque.b == Catch::Approx(surface.b));
    CHECK(opaque.a == Catch::Approx(1.0f));

    const jewel::render::ClearColor clear = jewel::detail::clearColorFor(surface, true);
    CHECK(clear.r == 0.0f);
    CHECK(clear.g == 0.0f);
    CHECK(clear.b == 0.0f);
    CHECK(clear.a == 0.0f);
}

TEST_CASE("Layered window pixels match linear compositing in DWM sRGB space", "[window]") {
    using jewel::detail::LayeredWindowPixel;
    // DWM 在 sRGB 字节空间做预乘合成：out = C + (1 - a) * bg。
    const auto dwmComposite = [](std::uint8_t channel, std::uint8_t alpha, std::uint8_t background) {
        const double a = static_cast<double>(alpha) / 255.0;
        return static_cast<double>(channel) + (1.0 - a) * static_cast<double>(background);
    };

    // 全透明保持清零，不透明保留原始字节。
    const LayeredWindowPixel transparent = jewel::detail::layeredWindowPixel(12, 34, 56, 0);
    CHECK(transparent.red == 0);
    CHECK(transparent.green == 0);
    CHECK(transparent.blue == 0);
    CHECK(transparent.alpha == 0);
    const LayeredWindowPixel opaque = jewel::detail::layeredWindowPixel(12, 34, 56, 255);
    CHECK(opaque.red == 12);
    CHECK(opaque.green == 34);
    CHECK(opaque.blue == 56);
    CHECK(opaque.alpha == 255);

    // 黑色阴影 alpha 约 0.18：DWM 若直接按原始 alpha 叠加，浅色背景上的阴影会比窗口内
    // 线性混合深得多；校准后的等效 alpha 应让合成结果回到线性混合的值。
    const LayeredWindowPixel shadow = jewel::detail::layeredWindowPixel(0, 0, 0, 46);
    CHECK(shadow.red == 0);
    CHECK(shadow.green == 0);
    CHECK(shadow.blue == 0);
    CHECK(shadow.alpha == Catch::Approx(21).margin(1));
    const float background = 250.0f / 255.0f;
    const float linearShadow =
        jewel::srgbFromLinear(jewel::linearFromSrgb(background) * (1.0f - 46.0f / 255.0f));
    CHECK(dwmComposite(shadow.red, shadow.alpha, 250) ==
          Catch::Approx(linearShadow * 255.0f).margin(2.0));

    // 白色 50% 覆盖率：原始读回值约 188（sRGB(0.5)）、alpha 128；换算后 RGB 与 alpha
    // 必须保持有效的预乘关系，并在黑底上还原线性混合的 sRGB 结果。
    const LayeredWindowPixel edge = jewel::detail::layeredWindowPixel(188, 188, 188, 128);
    CHECK(edge.red == Catch::Approx(188).margin(1));
    CHECK(edge.alpha == Catch::Approx(188).margin(1));
    CHECK(dwmComposite(edge.red, edge.alpha, 0) ==
          Catch::Approx(jewel::srgbFromLinear(0.5f) * 255.0f).margin(2.0));

    // 中性色在各个覆盖率下，黑底与白底两端的 DWM 合成结果都要与线性混合一致。
    const float straightLinear = jewel::linearFromSrgb(128.0f / 255.0f);
    for (const std::uint8_t alpha : {std::uint8_t{64}, std::uint8_t{128}, std::uint8_t{192}}) {
        const float coverage = static_cast<float>(alpha) / 255.0f;
        const std::uint8_t encoded = static_cast<std::uint8_t>(std::lround(
            jewel::srgbFromLinear(straightLinear * coverage) * 255.0f));
        const LayeredWindowPixel pixel =
            jewel::detail::layeredWindowPixel(encoded, encoded, encoded, alpha);
        const float overBlack = jewel::srgbFromLinear(straightLinear * coverage) * 255.0f;
        const float overWhite =
            jewel::srgbFromLinear(straightLinear * coverage + (1.0f - coverage)) * 255.0f;
        CHECK(dwmComposite(pixel.red, pixel.alpha, 0) == Catch::Approx(overBlack).margin(2.0));
        CHECK(dwmComposite(pixel.red, pixel.alpha, 255) == Catch::Approx(overWhite).margin(2.0));
    }
}

TEST_CASE("Widget bounds add up to window coordinates", "[window]") {
    // 浮层拿这个矩形当锚点：它必须是窗口客户区坐标，而不是某一层父控件的坐标。
    Dispatcher dispatcher;
    Ref<jewel::Border> root(new jewel::Border(dispatcher));
    Ref<jewel::Border> middle(new jewel::Border(dispatcher));
    Ref<jewel::Border> leaf(new jewel::Border(dispatcher));
    jewel::detail::WidgetAccess::setChildren(*middle, {leaf});
    jewel::detail::WidgetAccess::setChildren(*root, {middle});

    jewel::detail::measureWidget(*root, jewel::Size{400.0f, 300.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 400.0f, 300.0f});
    jewel::detail::arrangeWidget(*middle, jewel::Rect{10.0f, 20.0f, 200.0f, 100.0f});
    jewel::detail::arrangeWidget(*leaf, jewel::Rect{5.0f, 6.0f, 30.0f, 24.0f});

    const jewel::Rect bounds = leaf->boundsInRoot();
    CHECK(bounds.x == Catch::Approx(15.0f));
    CHECK(bounds.y == Catch::Approx(26.0f));
    CHECK(bounds.width == Catch::Approx(30.0f));
    CHECK(bounds.height == Catch::Approx(24.0f));
    // 根自己的边界不计入：窗口的布局边界永远是客户区原点。
    CHECK(middle->boundsInRoot().x == Catch::Approx(10.0f));
    // 没有窗口时 `rootWindow()` 是空的，浮层据此判断"现在还不能弹"。
    CHECK(leaf->rootWindow() == nullptr);
}

TEST_CASE("An owned window ends with its owner and does not count as a window", "[window]") {
    // 浮层的三条账：配置原样留在窗口上、不算"独立窗口"、归属窗口一关就跟着关。
    Dispatcher dispatcher;
    Ref<Window> owner(new Window(WindowOptions{}, dispatcher));
    WindowOptions options;
    options.mode = WindowMode::Popup;
    options.owner = owner.get();
    options.activatesOnShow = false;
    options.position = jewel::Point{100.0f, 200.0f};
    Ref<Window> popup(new Window(options, dispatcher));

    CHECK(popup->options().owner == owner.get());
    CHECK_FALSE(popup->options().activatesOnShow);
    REQUIRE(popup->options().position.has_value());
    CHECK(popup->options().position->x == Catch::Approx(100.0f));
    CHECK(owner->options().owner == nullptr);

    jewel::detail::registerWindow(*owner);
    jewel::detail::registerWindow(*popup);
    CHECK(jewel::detail::openWindows().size() == 2);
    // 浮层不算独立窗口：它随归属窗口出现与消失，不该决定应用是否还活着。
    CHECK(jewel::detail::primaryWindowCount() == 1);

    // 浮层被当成活动窗口之后注销，活动窗口要回到独立窗口而不是留空。
    jewel::detail::setActiveWindow(popup.get());
    owner->close();
    CHECK(popup->isClosed());
    CHECK(jewel::detail::openWindows().empty());
    CHECK(jewel::detail::primaryWindowCount() == 0);
    CHECK(jewel::detail::activeWindow() == nullptr);
}

TEST_CASE("Window content goes through the ContentControl API", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));

    CHECK_FALSE(window->content().isValid());
    auto* asContentControl = static_cast<ContentControl*>(window.get());
    REQUIRE(asContentControl != nullptr);
    CHECK_FALSE(asContentControl->content().isValid());

    window->content(ElementAccess::make(ContentProbe::typeTag(), "body", 0, {}, nullptr));
    CHECK(window->content().isValid());
    CHECK(window->content().key() == "body");
    // 在窗口显示之前，内容只是一个元素；此时还没有挂载任何东西。
    CHECK(window->children().empty());

    window->contentTemplate(ControlTemplate{window->content()});
    CHECK(window->contentTemplate().isValid());

    // 控件通道也来自基类：它保存视图并清空元素，
    // 挂载仍然要等到原生窗口出现。
    Ref<jewel::test::FixedSizeWidget> view(
        new jewel::test::FixedSizeWidget(dispatcher, jewel::Size{10.0f, 10.0f}));
    window->content(view);
    CHECK(window->contentView().get() == view.get());
    CHECK_FALSE(window->content().isValid());
    CHECK(window->children().empty());
}

TEST_CASE("Windows are reference counted", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    const WeakRef<Window> weak(window);

    CHECK(window->refCount() == 1);
    CHECK_FALSE(weak.expired());
    window = nullptr;
    CHECK(weak.expired());
}

TEST_CASE("Showing a window mounts its content", "[window]") {
    WindowContentProbe::checked = false;
    WindowContentProbe::rendererUnavailable = false;

    const int code = Application::run<WindowContentProbe>();
    if (WindowContentProbe::rendererUnavailable) {
        SKIP("no renderer available");
    }
    CHECK(code == 0);
    CHECK(WindowContentProbe::checked);
}

namespace {

// 显示一个内容为现成控件而非元素的窗口。
struct WindowViewProbe final : Application {
    static inline bool checked = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = jewel::LogLevel::Error;
    }

    void onStart() override {
        view_ = Ref<ContentProbe>(new ContentProbe(Dispatcher::current()));
        window_ = Ref<Window>(new Window(WindowOptions{}));
        window_->content(view_);
        // 原生窗口存在之前，视图不会被挂载。
        checked =
            !window_->content().isValid() && window_->children().empty() && !view_->isLoaded();
        try {
            window_->show();
            checked = checked && window_->children().size() == 1 &&
                      window_->children()[0].get() == view_.get() &&
                      view_->parent() == window_.get() && view_->isLoaded() &&
                      view_->layoutBounds().width == window_->layoutBounds().width &&
                      view_->layoutBounds().height == window_->layoutBounds().height;
            // 清空内容会卸载视图并断开父链接。
            window_->content(Element{});
            checked = checked && window_->children().empty() && view_->parent() == nullptr &&
                      !view_->isLoaded();
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        window_->close();
        Application::current().requestExit(0);
    }

private:
    Ref<ContentProbe> view_;
    Ref<Window> window_;
};

} // namespace

TEST_CASE("A window hosts a ready made widget", "[window]") {
    WindowViewProbe::checked = false;
    WindowViewProbe::rendererUnavailable = false;

    const int code = Application::run<WindowViewProbe>();
    if (WindowViewProbe::rendererUnavailable) {
        SKIP("no renderer available");
    }
    CHECK(code == 0);
    CHECK(WindowViewProbe::checked);
}

TEST_CASE("Window host properties go through property keys", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(
        new Window(WindowOptions{.title = "start", .width = 320.0f, .height = 200.0f}, dispatcher));

    CHECK(window->title() == "start");
    CHECK(window->getProperty(Window::TitleProperty) == "start");
    CHECK(window->getProperty(Window::ClientSizeProperty) == (jewel::Size{320.0f, 200.0f}));

    // 标题只是宿主状态：写完通知观察者，不进布局或绘制通道。
    std::string observed;
    const jewel::Subscription subscription = window->observeProperty(
        Window::TitleProperty, [&observed](const std::string& value) { observed = value; });
    const std::uint64_t measure = window->measureVersion();
    const std::uint64_t paint = window->paintVersion();
    window->title("renamed");
    CHECK(window->title() == "renamed");
    CHECK(window->getProperty(Window::TitleProperty) == "renamed");
    CHECK(observed == "renamed");
    CHECK(window->measureVersion() == measure);
    CHECK(window->paintVersion() == paint);

    // 同一个标题不算变化，不会再通知一次。
    observed.clear();
    window->title("renamed");
    CHECK(observed.empty());

    // 客户区尺寸是布局输入：写入后请求重新测量。
    window->resize(640.0f, 480.0f);
    CHECK(window->getProperty(Window::ClientSizeProperty) == (jewel::Size{640.0f, 480.0f}));
    CHECK(window->width() == 640.0f);
    CHECK(window->height() == 480.0f);
    CHECK(window->measureVersion() > measure);
}

TEST_CASE("Bindings drive window host properties", "[window]") {
    jewel::Property<std::string> title{std::string("bound")};
    jewel::Property<jewel::Size> size{jewel::Size{400.0f, 300.0f}};

    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    // 窗口是命令式创建的根，没有元素通道：绑定直接挂在控件上。
    window->bindProperty(Window::TitleProperty, jewel::bind(title));
    window->bindProperty(Window::ClientSizeProperty, jewel::bindTwoWay(size));

    CHECK(window->title() == "bound");
    CHECK(window->getProperty(Window::ClientSizeProperty) == (jewel::Size{400.0f, 300.0f}));

    // 来源 -> 窗口。
    title.set("live");
    CHECK(window->title() == "live");
    size.set(jewel::Size{500.0f, 360.0f});
    CHECK(window->width() == 500.0f);
    CHECK(window->height() == 360.0f);

    // 窗口 -> 来源：双向绑定把控件侧的写入送回 Property。
    window->resize(800.0f, 600.0f);
    CHECK(size.get() == (jewel::Size{800.0f, 600.0f}));
}

TEST_CASE("Window appearance options are recorded before the window exists", "[window]") {
    Dispatcher dispatcher;
    WindowOptions options;
    options.mode = WindowMode::Borderless;
    options.corner = WindowCornerPreference::Square;
    options.backdrop = WindowBackdrop::Acrylic;
    options.darkTitleBar = true;
    options.borderColor = jewel::Color::fromArgb(0xFF7C5CFF);

    Ref<Window> window(new Window(options, dispatcher));
    // 窗口还没显示：这些外观设置应当安静地失效，拖动请求也一样，且不会把它变成可见。
    window->setCornerPreference(WindowCornerPreference::Small);
    window->setBackdrop(WindowBackdrop::Tabbed);
    window->setDarkTitleBar(false);
    window->setBorderColor(std::nullopt);
    window->drag();
    CHECK_FALSE(window->isVisible());
}

TEST_CASE("Capabilities answer every feature consistently", "[window]") {
    Dispatcher dispatcher;
    Ref<Window> window(new Window(WindowOptions{}, dispatcher));
    const WindowCapabilities capabilities = window->capabilities();
    // `supports()` 必须与各项能力字段逐一相符：没实现的能力不能谎报支持。
    CHECK(capabilities.supports(WindowFeature::CornerPreference) ==
          capabilities.cornerPreference);
    CHECK(capabilities.supports(WindowFeature::Backdrop) == capabilities.backdrop);
    CHECK(capabilities.supports(WindowFeature::BorderColor) == capabilities.borderColor);
    CHECK(capabilities.supports(WindowFeature::DarkTitleBar) == capabilities.darkTitleBar);
}
