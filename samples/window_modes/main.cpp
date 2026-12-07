// 窗口外观与自绘标题栏：无标题栏窗口 + `Window::drag()`。
//
// 这是 S7.1 的手工验收样例：
//   • 顶部是自绘标题栏，在它上面按下并拖动会移动窗口（与拖动系统标题栏一致）；
//   • 右侧 × 关闭窗口；
//   • 下面两行切换圆角偏好与 DWM 边框颜色，不支持的平台会静默忽略。
//
// 启动时把系统的窗口外观能力打印到日志，便于确认"看起来没变化"是因为系统不支持。

#include <jewel/jewel.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>

namespace {

jewel::Color color(std::uint32_t argb) {
    return jewel::Color::fromArgb(argb);
}

jewel::Shape box(jewel::Rect rect, float radius) {
    return jewel::rectShape(rect, jewel::CornerRadii::uniform(radius));
}

constexpr float kTitleBarHeight = 44.0f;
constexpr float kRowHeight = 44.0f;
constexpr float kMargin = 16.0f;

const char* cornerName(jewel::WindowCornerPreference preference) {
    switch (preference) {
    case jewel::WindowCornerPreference::Default:
        return "跟随系统";
    case jewel::WindowCornerPreference::Square:
        return "直角";
    case jewel::WindowCornerPreference::Round:
        return "圆角";
    case jewel::WindowCornerPreference::Small:
        return "小圆角";
    }
    return "?";
}

/// 无标题栏窗口的全部内容：自绘标题栏 + 两个外观开关。
///
/// 标题栏的拖动直接交给系统（`Window::drag()`），因此缩放、吸附与多显示器位移都由
/// 系统处理，控件层只需要知道"用户按在标题栏上了"。
class ChromePage final : public jewel::Control {
public:
    ChromePage(jewel::Dispatcher& dispatcher, jewel::Window& window,
               jewel::WindowCornerPreference corner)
        : Control(dispatcher), window_(&window), corner_(corner) {}

    jewel::TypeId typeId() const noexcept override { return typeIdOf<ChromePage>(); }

protected:
    void paint(jewel::PaintContext& context) override {
        const jewel::Rect bounds = localBounds();
        if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
            return;
        }
        context.drawShape(box(bounds, 0.0f), jewel::SolidBrush{color(0xFF14151B)});
        context.drawShape(box({0.0f, 0.0f, bounds.width, kTitleBarHeight}, 0.0f),
                          jewel::SolidBrush{color(0xFF1D1F28)});
        context.drawShape(box({0.0f, kTitleBarHeight - 1.0f, bounds.width, 1.0f}, 0.0f),
                          jewel::SolidBrush{color(0xFF2C2F3A)});
        context.drawShape(box(closeRect(bounds), 6.0f),
                          jewel::SolidBrush{closeHovered_ ? color(0xFFE5484D) : color(0xFF2A2D38)});

        ensureText(context.dpiScale());
        context.drawText(title_, {kMargin, 12.0f}, jewel::SolidBrush{color(0xFFE8ECF6)});
        context.drawText(close_, {closeRect(bounds).x + 11.0f, 10.0f},
                         jewel::SolidBrush{color(0xFFE8ECF6)});

        const jewel::Rect cornerRow = rowRect(bounds, 0);
        const jewel::Rect borderRow = rowRect(bounds, 1);
        context.drawShape(box(cornerRow, 8.0f), jewel::SolidBrush{color(0xFF1D1F28)});
        context.drawShape(box(borderRow, 8.0f), jewel::SolidBrush{color(0xFF1D1F28)});
        context.drawText(cornerLabel_, {cornerRow.x + 12.0f, cornerRow.y + 12.0f},
                         jewel::SolidBrush{color(0xFFAAB2C5)});
        context.drawText(borderLabel_, {borderRow.x + 12.0f, borderRow.y + 12.0f},
                         jewel::SolidBrush{color(0xFFAAB2C5)});
        context.drawText(hint_, {kMargin, bounds.height - 30.0f},
                         jewel::SolidBrush{color(0xFF6C7488)});
    }

    void onPointerEvent(jewel::PointerEventArgs& args) override {
        const jewel::Rect bounds = localBounds();
        switch (args.action) {
        case jewel::PointerAction::Down:
            if (args.button != jewel::PointerButton::Left) {
                break;
            }
            if (contains(closeRect(bounds), args.position)) {
                args.handled = true;
                window_->close();
                break;
            }
            if (args.position.y < kTitleBarHeight) {
                // 标题栏：把这一串鼠标事件交给系统，窗口跟随指针移动。
                args.handled = true;
                window_->drag();
                break;
            }
            if (contains(rowRect(bounds, 0), args.position)) {
                args.handled = true;
                cycleCorner();
                break;
            }
            if (contains(rowRect(bounds, 1), args.position)) {
                args.handled = true;
                toggleBorderColor();
                break;
            }
            break;
        case jewel::PointerAction::Move: {
            const bool hovered = contains(closeRect(bounds), args.position);
            if (hovered != closeHovered_) {
                closeHovered_ = hovered;
                invalidatePaint();
            }
            break;
        }
        case jewel::PointerAction::Leave:
            closeHovered_ = false;
            invalidatePaint();
            break;
        default:
            break;
        }
    }

private:
    static bool contains(const jewel::Rect& rect, jewel::Point point) {
        return point.x >= rect.x && point.x < rect.right() && point.y >= rect.y &&
               point.y < rect.bottom();
    }

    static jewel::Rect closeRect(jewel::Rect bounds) {
        return {bounds.width - kMargin - 32.0f, 8.0f, 32.0f, 28.0f};
    }

    static jewel::Rect rowRect(jewel::Rect bounds, int index) {
        const float y = kTitleBarHeight + kMargin + static_cast<float>(index) * (kRowHeight + 8.0f);
        return {kMargin, y, std::max(bounds.width - kMargin * 2.0f, 120.0f), kRowHeight};
    }

    void cycleCorner() {
        switch (corner_) {
        case jewel::WindowCornerPreference::Default:
            corner_ = jewel::WindowCornerPreference::Square;
            break;
        case jewel::WindowCornerPreference::Square:
            corner_ = jewel::WindowCornerPreference::Round;
            break;
        case jewel::WindowCornerPreference::Round:
            corner_ = jewel::WindowCornerPreference::Small;
            break;
        case jewel::WindowCornerPreference::Small:
            corner_ = jewel::WindowCornerPreference::Default;
            break;
        }
        window_->setCornerPreference(corner_);
        jewel::log(jewel::LogLevel::Info, std::string("corner preference: ") + cornerName(corner_));
        labelsDirty_ = true;
        invalidatePaint();
    }

    void toggleBorderColor() {
        borderHighlight_ = !borderHighlight_;
        window_->setBorderColor(borderHighlight_ ? std::optional<jewel::Color>(color(0xFF7C5CFF))
                                                 : std::nullopt);
        jewel::log(jewel::LogLevel::Info,
                   borderHighlight_ ? "border colour on" : "border colour off");
        labelsDirty_ = true;
        invalidatePaint();
    }

    void ensureText(float dpiScale) {
        if (!labelsDirty_ && layoutDpi_ == dpiScale) {
            return;
        }
        layoutDpi_ = dpiScale;
        labelsDirty_ = false;
        jewel::TextStyle style;
        style.font = jewel::Font::systemUI(15.0f);
        title_ = jewel::TextLayout::create(window_->title(), style, 0.0f, dpiScale);
        close_ = jewel::TextLayout::create("x", style, 0.0f, dpiScale);
        cornerLabel_ = jewel::TextLayout::create(
            std::string("圆角：") + cornerName(corner_) + "（点击切换）", style, 0.0f, dpiScale);
        borderLabel_ = jewel::TextLayout::create(
            std::string("DWM 边框颜色：") + (borderHighlight_ ? "开" : "关") + "（点击切换）", style,
            0.0f, dpiScale);
        hint_ = jewel::TextLayout::create("拖动标题栏移动窗口", style, 0.0f, dpiScale);
    }

    jewel::Window* window_ = nullptr;
    jewel::WindowCornerPreference corner_ = jewel::WindowCornerPreference::Round;
    bool borderHighlight_ = true;
    bool closeHovered_ = false;
    bool labelsDirty_ = true;
    float layoutDpi_ = 0.0f;
    jewel::TextLayout title_;
    jewel::TextLayout close_;
    jewel::TextLayout cornerLabel_;
    jewel::TextLayout borderLabel_;
    jewel::TextLayout hint_;
};

} // namespace

class WindowModesApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[选项]");
        cli.addOption({.name = "--normal", .help = "使用系统标题栏启动"});
        cli.addOption({.name = "--corner",
                       .valueName = "default|square|round|small",
                       .help = "启动时的圆角偏好"});
        normal_ = cli.has("--normal");
        if (const auto corner = cli.value("--corner")) {
            if (*corner == "default") {
                corner_ = jewel::WindowCornerPreference::Default;
            } else if (*corner == "square") {
                corner_ = jewel::WindowCornerPreference::Square;
            } else if (*corner == "round") {
                corner_ = jewel::WindowCornerPreference::Round;
            } else if (*corner == "small") {
                corner_ = jewel::WindowCornerPreference::Small;
            }
        }
        options.appName = "window_modes";
    }

    void onStart() override {
        jewel::WindowOptions options;
        options.title = "JewelUI 窗口外观";
        options.width = 640.0f;
        options.height = 420.0f;
        // 无标题栏：保留可缩放边框，标题栏由内容自绘并调用 `drag()`。
        options.mode = normal_ ? jewel::WindowMode::Normal : jewel::WindowMode::TitleBarless;
        options.corner = corner_;

        window_ = jewel::Ref<jewel::Window>(new jewel::Window(options));
        const jewel::WindowCapabilities capabilities = window_->capabilities();
        jewel::log(jewel::LogLevel::Info,
                   std::string("window capabilities: corner=") +
                       (capabilities.cornerPreference ? "yes" : "no") +
                       " backdrop=" + (capabilities.backdrop ? "yes" : "no") +
                       " borderColor=" + (capabilities.borderColor ? "yes" : "no") +
                       " darkTitleBar=" + (capabilities.darkTitleBar ? "yes" : "no"));

        page_ = jewel::Ref<ChromePage>(
            new ChromePage(jewel::Dispatcher::current(), *window_, corner_));
        window_->content(page_);
        window_->show();
        jewel::log(jewel::LogLevel::Info,
                   "window_modes shown; drag the custom title bar to move it");
    }

private:
    bool normal_ = false;
    jewel::WindowCornerPreference corner_ = jewel::WindowCornerPreference::Round;
    jewel::Ref<jewel::Window> window_;
    jewel::Ref<ChromePage> page_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<WindowModesApp>(argc, argv);
}
