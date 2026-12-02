#include <jewel/jewel.hpp>

#include <algorithm>
#include <memory>
#include <string>

namespace {

jewel::Color color(std::uint32_t argb) {
    return jewel::Color::fromArgb(argb);
}

jewel::Shape box(jewel::Rect rect, float radius) {
    jewel::BoxShape shape;
    shape.size = {rect.x + rect.width, rect.y + rect.height};
    shape.edgeInsets = {rect.x, rect.y, 0.0f, 0.0f};
    shape.corners = jewel::CornerRadii::uniform(radius);
    return static_cast<jewel::Shape>(shape);
}

/// One screen that exercises the current pipeline: gradients, rounded boxes with
/// outlines, ellipse SDFs and real text through the glyph atlas.
class DemoPage final : public jewel::Widget {
public:
    explicit DemoPage(jewel::Dispatcher& dispatcher) : Widget(dispatcher) {}

    jewel::TypeId typeId() const noexcept override { return typeIdOf<DemoPage>(); }

protected:
    void paint(jewel::PaintContext& context) override {
        const jewel::Rect bounds = localBounds();
        if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
            return;
        }

        jewel::LinearGradientBrush backdrop;
        backdrop.start = {0.0f, 0.0f};
        backdrop.end = {0.6f, 1.0f};
        backdrop.stops = {{0.0f, color(0xFF0B1020)}, {1.0f, color(0xFF1A2743)}};
        context.drawShape(box(bounds, 0.0f), backdrop);

        const float margin = 48.0f;
        const float width = std::max(bounds.width - margin * 2.0f, 120.0f);
        const float height = std::min(std::max(bounds.height - margin * 2.0f, 120.0f), 320.0f);
        const jewel::Rect card{margin, margin, width, height};

        jewel::StrokeStyle outline;
        outline.width = 1.0f;
        outline.brush = jewel::SolidBrush{color(0xFF2E3B57)};
        context.drawShape(box(card, 20.0f), jewel::Brush{}, outline);
        context.drawShape(box(card, 20.0f), jewel::SolidBrush{color(0xFF1B2436)});

        // Accent disc: a radial gradient clipped by an ellipse SDF.
        const float disc = std::min(card.height * 0.45f, 96.0f);
        const jewel::Rect discBounds{card.right() - disc - 32.0f, card.y + 32.0f, disc, disc};
        jewel::RadialGradientBrush accent;
        accent.stops = {{0.0f, color(0xFF7C5CFF)}, {1.0f, color(0xFF3D6BFF)}};
        context.drawShape(jewel::EllipseShape{discBounds}, accent);

        ensureTextLayouts(context.dpiScale());
        if (!title_.empty()) {
            context.drawText(
                title_, {card.x + 32.0f, card.y + 28.0f}, jewel::SolidBrush{color(0xFFF2F5FF)});
        }
        if (!subtitle_.empty()) {
            context.drawText(
                subtitle_, {card.x + 32.0f, card.y + 86.0f}, jewel::SolidBrush{color(0xFF9FB0CC)});
        }

        // Swatches: three rounded bars along the bottom of the card.
        const float barWidth = std::min((card.width - 64.0f - 32.0f) / 3.0f, 120.0f);
        const float barTop = card.bottom() - 56.0f;
        context.drawShape(box({card.x + 32.0f, barTop, barWidth, 24.0f}, 12.0f),
                          jewel::SolidBrush{color(0xFF4C8DFF)});
        context.drawShape(box({card.x + 48.0f + barWidth, barTop, barWidth, 24.0f}, 12.0f),
                          jewel::SolidBrush{color(0xFF35C4A0)});
        context.drawShape(box({card.x + 64.0f + barWidth * 2.0f, barTop, barWidth, 24.0f}, 12.0f),
                          jewel::SolidBrush{color(0xFFFFB347)});
    }

private:
    /// Layouts carry the DPI they were shaped at, so a monitor change rebuilds them.
    void ensureTextLayouts(float dpiScale) {
        if (!title_.empty() && layoutDpi_ == dpiScale) {
            return;
        }
        layoutDpi_ = dpiScale;
        jewel::TextStyle heading;
        heading.font = jewel::Font::systemUI(34.0f);
        heading.wrapping = jewel::TextWrapping::NoWrap;
        title_ = jewel::TextLayout::create("JewelUI", heading, 0.0f, dpiScale);

        jewel::TextStyle body;
        body.font = jewel::Font::systemUI(15.0f);
        body.wrapping = jewel::TextWrapping::NoWrap;
        subtitle_ =
            jewel::TextLayout::create("M3 · 控件、布局与 GPU 渲染已贯通", body, 0.0f, dpiScale);
    }

    jewel::TextLayout title_;
    jewel::TextLayout subtitle_;
    float layoutDpi_ = 0.0f;
};

} // namespace

/// The smallest meaningful application: describe a window, show it, exit when it
/// closes. main() stays a single line.
class HelloApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[文件]");
        cli.addOption({.name = "--title", .valueName = "text", .help = "窗口标题"});
        if (const auto title = cli.value("--title")) {
            windowOptions_.title = std::string(*title);
        }
        options.appName = "hello_world";
    }

    void onStart() override {
        window_ = jewel::Ref<jewel::Window>(new jewel::Window(windowOptions_));
        page_ = jewel::Ref<DemoPage>(new DemoPage(jewel::Dispatcher::current()));
        window_->content(page_);
        window_->show();
        jewel::log(jewel::LogLevel::Info, "window shown; close it to exit");
    }

private:
    jewel::WindowOptions windowOptions_;
    jewel::Ref<jewel::Window> window_;
    jewel::Ref<DemoPage> page_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<HelloApp>(argc, argv);
}
