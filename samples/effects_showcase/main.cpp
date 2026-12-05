// 效果与合成路径（设计 02 §2.1、03 §7.2/§7.3，里程碑 S6.4）。
//
// 窗口里同时展示三件事：
//   * SDF 阴影：卡片下面的柔和投影，由形状距离场直接生成；
//   * 模糊画刷 `BlurBrush`：形状内部显示被模糊的身后内容；
//   * 亚克力 `AcrylicBrush`：背景模糊 + 色调 + 单像素噪点。
//
// 两个玻璃面板都画在条纹之后，画刷负责捕获、模糊身后的内容，再按形状的圆角遮罩
// 裁回形状内，所以模糊不会溢出圆角。关闭窗口即退出。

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

        // 背景：深色渐变 + 一排横贯窗口的细条纹，条纹是两块玻璃面板身后的内容。
        jewel::LinearGradientBrush backdrop;
        backdrop.start = {0.0f, 0.0f};
        backdrop.end = {0.7f, 1.0f};
        backdrop.stops = {{0.0f, color(0xFF0B1020)}, {1.0f, color(0xFF1B2A4A)}};
        context.drawShape(box(bounds, 0.0f), backdrop);

        const jewel::Color palette[6] = {color(0xFF7C5CFF), color(0xFF3D6BFF), color(0xFF35C4A0),
                                         color(0xFFFFB347), color(0xFFFF5C8A), color(0xFF62E0FF)};
        // 细条纹：大面积纯色被模糊后仍然是纯色，只有细条纹才能看出模糊把边缘抹开。
        const float stripeWidth = bounds.width / 12.0f;
        for (int index = 0; index < 12; ++index) {
            const jewel::Rect stripe{bounds.x + static_cast<float>(index) * stripeWidth,
                                     bounds.y + bounds.height * 0.34f, stripeWidth - 6.0f,
                                     bounds.height * 0.32f};
            context.drawShape(box(stripe, 10.0f), jewel::SolidBrush{palette[index % 6]});
        }

        // 左侧卡片：投影 + 主体 + 轮廓。
        const jewel::Rect card{bounds.width * 0.06f, bounds.height * 0.12f, bounds.width * 0.3f,
                               bounds.height * 0.28f};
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

        // 模糊画刷：形状内部看到的是被模糊的身后条纹，圆角之外保持原样。
        const jewel::Rect blurPanel{bounds.width * 0.4f, bounds.height * 0.16f,
                                    bounds.width * 0.24f, bounds.height * 0.34f};
        context.drawShape(box(blurPanel, 26.0f), jewel::BlurBrush{18.0f});

        // 亚克力画刷：同一片背景上再叠色调与噪点。
        const jewel::Rect acrylicPanel{bounds.width * 0.68f, bounds.height * 0.16f,
                                       bounds.width * 0.26f, bounds.height * 0.34f};
        jewel::AcrylicBrush acrylic;
        acrylic.tint = color(0x38EAF2FF);
        acrylic.blurRadius = 26.0f;
        acrylic.noiseOpacity = 0.06f;
        // Windows 亚克力会先把背景去饱和、再提亮一点，避免彩色内容透上来过艳。
        acrylic.saturation = 0.7f;
        acrylic.luminosity = 0.06f;
        context.drawShape(box(acrylicPanel, 26.0f), acrylic);

        // 嵌套组：半透明容器里塞几根条纹，再用模糊画刷盖住中间。
        // 画刷的背景只能取到同一个组里的内容，正好用来验证嵌套离屏合成。
        const jewel::Rect nested{bounds.width * 0.06f, bounds.height * 0.56f, bounds.width * 0.34f,
                                 bounds.height * 0.26f};
        context.pushLayer(0.75f);
        context.drawShape(box(nested, 18.0f), jewel::SolidBrush{color(0xFF12203A)});
        const float barWidth = (nested.width - 24.0f) / 6.0f;
        for (int index = 0; index < 6; ++index) {
            const jewel::Rect bar{nested.x + 12.0f + static_cast<float>(index) * barWidth,
                                  nested.y + 12.0f, barWidth - 5.0f, nested.height - 24.0f};
            context.drawShape(box(bar, 6.0f), jewel::SolidBrush{palette[index % 6]});
        }
        const jewel::Rect nestedGlass{nested.x + nested.width * 0.34f, nested.y + 24.0f,
                                      nested.width * 0.4f, nested.height - 48.0f};
        context.drawShape(box(nestedGlass, 14.0f), jewel::BlurBrush{10.0f});
        context.popLayer();

        ensureTextLayouts(context.dpiScale());
        if (!title_.empty()) {
            context.drawText(title_, {card.x + 24.0f, card.y + 24.0f},
                             jewel::SolidBrush{color(0xFFF2F5FF)});
        }
        if (!caption_.empty()) {
            context.drawText(caption_, {card.x + 24.0f, card.y + 68.0f},
                             jewel::SolidBrush{color(0xFF9FB0CC)});
        }
        if (!blurTitle_.empty()) {
            context.drawText(blurTitle_, {blurPanel.x, blurPanel.bottom() + 14.0f},
                             jewel::SolidBrush{color(0xFFE7ECF8)});
        }
        if (!acrylicTitle_.empty()) {
            context.drawText(acrylicTitle_, {acrylicPanel.x, acrylicPanel.bottom() + 14.0f},
                             jewel::SolidBrush{color(0xFFE7ECF8)});
        }
        if (!hint_.empty()) {
            context.drawText(hint_, {bounds.width * 0.06f, bounds.height - 52.0f},
                             jewel::SolidBrush{color(0xFF5E708F)});
        }
        if (!nestedTitle_.empty()) {
            context.drawText(nestedTitle_, {nested.x, nested.bottom() + 10.0f},
                             jewel::SolidBrush{color(0xFFE7ECF8)});
        }
    }

private:
    void ensureTextLayouts(float dpiScale) {
        if (layoutDpi_ == dpiScale && !title_.empty()) {
            return;
        }
        layoutDpi_ = dpiScale;
        jewel::TextStyle heading;
        heading.font = jewel::Font::systemUI(24.0f);
        heading.wrapping = jewel::TextWrapping::NoWrap;
        title_ = jewel::TextLayout::create("SDF 阴影", heading, 0.0f, dpiScale);

        jewel::TextStyle body;
        body.font = jewel::Font::systemUI(14.0f);
        body.wrapping = jewel::TextWrapping::Wrap;
        caption_ =
            jewel::TextLayout::create("距离场直接生成软边\n不占离屏纹理", body, 220.0f, dpiScale);
        blurTitle_ = jewel::TextLayout::create("BlurBrush", body, 220.0f, dpiScale);
        acrylicTitle_ = jewel::TextLayout::create("AcrylicBrush", body, 220.0f, dpiScale);
        nestedTitle_ = jewel::TextLayout::create("嵌套组内模糊（组透明度 0.75）", body, 260.0f, dpiScale);

        jewel::TextStyle note;
        note.font = jewel::Font::systemUI(13.0f);
        note.wrapping = jewel::TextWrapping::NoWrap;
        hint_ = jewel::TextLayout::create(
            "S6.4：模糊画刷捕获身后的条纹并模糊；亚克力再加色调与单像素噪点，两者都裁在圆角内",
            note, 0.0f, dpiScale);
    }

    jewel::TextLayout title_;
    jewel::TextLayout caption_;
    jewel::TextLayout blurTitle_;
    jewel::TextLayout acrylicTitle_;
    jewel::TextLayout nestedTitle_;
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
        windowOptions.title = "JewelUI - 阴影 / 模糊画刷 / 亚克力（S6.4）";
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
