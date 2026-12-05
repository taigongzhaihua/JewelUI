// 效果与合成路径（设计 03 §7.2、§7.3，里程碑 S6.4）。
//
// 窗口里同时展示两件事：
//   * SDF 阴影：卡片下面的柔和投影，由形状距离场直接生成；
//   * 离屏图层 + 高斯模糊：右侧“磨砂玻璃”面板把身后的彩色条纹模糊掉，
//     整组还带 90% 不透明度。
//
// 关闭窗口即退出。

#include <jewel/jewel.hpp>

#include <algorithm>
#include <string>

namespace {

jewel::Color color(std::uint32_t argb) {
    return jewel::Color::fromArgb(argb);
}

jewel::Shape box(jewel::Rect rect, float radius) {
    return jewel::rectShape(rect, jewel::CornerRadii::uniform(radius));
}

class EffectsPage final : public jewel::Control {
public:
    explicit EffectsPage(jewel::Dispatcher& dispatcher) : Control(dispatcher) {
        focusable(true);
    }

    jewel::TypeId typeId() const noexcept override { return typeIdOf<EffectsPage>(); }

protected:
    void paint(jewel::PaintContext& context) override {
        const jewel::Rect bounds = localBounds();
        if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
            return;
        }

        // 背景：深色渐变 + 一排彩色条纹，条纹会被后面的磨砂面板模糊。
        jewel::LinearGradientBrush backdrop;
        backdrop.start = {0.0f, 0.0f};
        backdrop.end = {0.7f, 1.0f};
        backdrop.stops = {{0.0f, color(0xFF0B1020)}, {1.0f, color(0xFF1B2A4A)}};
        context.drawShape(box(bounds, 0.0f), backdrop);

        const jewel::Color palette[6] = {color(0xFF7C5CFF), color(0xFF3D6BFF), color(0xFF35C4A0),
                                         color(0xFFFFB347), color(0xFFFF5C8A), color(0xFF62E0FF)};

        // 左侧卡片：投影 + 主体 + 轮廓。
        const jewel::Rect card{bounds.width * 0.06f, bounds.height * 0.16f,
                               bounds.width * 0.34f, bounds.height * 0.3f};
        jewel::ShadowStyle shadow;
        shadow.color = color(0x8A000000);
        shadow.blurRadius = 28.0f;
        shadow.offset = {0.0f, 14.0f};
        context.drawShadow(box(card, 24.0f), shadow);
        context.drawShape(box(card, 24.0f), jewel::SolidBrush{color(0xFF1E2740)});
        jewel::StrokeStyle outline;
        outline.width = 1.5f;
        outline.brush = jewel::SolidBrush{color(0xFF3A4A6B)};
        context.drawShape(box(card, 24.0f), jewel::Brush{}, outline);

        // 右侧面板：先画一块不透明的深色底板（在组外，保持锐利）。
        const jewel::Rect glass{bounds.width * 0.52f, bounds.height * 0.3f, bounds.width * 0.42f,
                                bounds.height * 0.44f};
        context.drawShape(box(glass, 28.0f), jewel::SolidBrush{color(0xFF0E1729)});

        // 组内：一排彩色条纹，由合成组的 blurRadius 整体模糊后按 90% 盖回底板。
        // 注意 `pushLayer` 的模糊作用于**组自身的内容**，不是身后的背景。
        const float stripeWidth = glass.width / 6.0f;
        // 组内容裁剪在卡片圆角内：模糊不会溢出卡片边框。
        context.pushClip(box(glass, 28.0f));
        context.pushLayer(0.9f, 14.0f);
        for (int index = 0; index < 6; ++index) {
            const jewel::Rect stripe{glass.x + static_cast<float>(index) * stripeWidth,
                                     glass.y + 24.0f, stripeWidth - 10.0f, glass.height - 48.0f};
            context.drawShape(box(stripe, 22.0f), jewel::SolidBrush{palette[index % 6]});
        }
        context.popLayer();
        context.popClip();

        // 组外再画一条锐利的同色条纹作对照：它不受图层模糊影响。
        context.drawShape(
            box({bounds.width * 0.06f, bounds.height * 0.72f, bounds.width * 0.34f, 18.0f}, 9.0f),
            jewel::SolidBrush{color(0xFF62E0FF)});

        ensureTextLayouts(context.dpiScale());
        if (!title_.empty()) {
            context.drawText(title_, {card.x + 28.0f, card.y + 28.0f},
                             jewel::SolidBrush{color(0xFFF2F5FF)});
        }
        if (!caption_.empty()) {
            context.drawText(caption_, {card.x + 28.0f, card.y + 76.0f},
                             jewel::SolidBrush{color(0xFF9FB0CC)});
        }
        if (!glassTitle_.empty()) {
            context.drawText(glassTitle_, {glass.x, glass.bottom() + 16.0f},
                             jewel::SolidBrush{color(0xFFE7ECF8)});
        }
        if (!hint_.empty()) {
            context.drawText(hint_, {bounds.width * 0.06f, bounds.height - 56.0f},
                             jewel::SolidBrush{color(0xFF5E708F)});
        }
    }

private:
    void ensureTextLayouts(float dpiScale) {
        if (layoutDpi_ == dpiScale && !title_.empty()) {
            return;
        }
        layoutDpi_ = dpiScale;
        jewel::TextStyle heading;
        heading.font = jewel::Font::systemUI(26.0f);
        heading.wrapping = jewel::TextWrapping::NoWrap;
        title_ = jewel::TextLayout::create("SDF 阴影", heading, 0.0f, dpiScale);

        jewel::TextStyle body;
        body.font = jewel::Font::systemUI(14.0f);
        body.wrapping = jewel::TextWrapping::Wrap;
        caption_ =
            jewel::TextLayout::create("距离场直接生成软边\n不占离屏纹理", body, 200.0f, dpiScale);
        glassTitle_ =
            jewel::TextLayout::create("离屏组 + 高斯模糊（作用于组内内容）", body, 400.0f, dpiScale);

        jewel::TextStyle note;
        note.font = jewel::Font::systemUI(13.0f);
        note.wrapping = jewel::TextWrapping::NoWrap;
        hint_ = jewel::TextLayout::create(
            "S6.4：左侧是 SDF 阴影；右侧条纹在离屏组里被 blurRadius = 14 DIP 模糊，整组 90% 不透明",
            note, 0.0f, dpiScale);
    }

    jewel::TextLayout title_;
    jewel::TextLayout caption_;
    jewel::TextLayout glassTitle_;
    jewel::TextLayout hint_;
    float layoutDpi_ = 0.0f;
};

} // namespace

class EffectsApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("");
        options.appName = "effects_showcase";
    }

    void onStart() override {
        jewel::WindowOptions windowOptions;
        windowOptions.title = "JewelUI - 阴影与图层模糊（S6.4）";
        windowOptions.width = 880.0f;
        windowOptions.height = 560.0f;
        window_ = jewel::Ref<jewel::Window>(new jewel::Window(windowOptions));
        page_ = jewel::Ref<EffectsPage>(new EffectsPage(jewel::Dispatcher::current()));
        window_->content(page_);
        window_->show();
        jewel::log(jewel::LogLevel::Info, "effects window shown; close it to exit");
    }

private:
    jewel::Ref<jewel::Window> window_;
    jewel::Ref<EffectsPage> page_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<EffectsApp>(argc, argv);
}
