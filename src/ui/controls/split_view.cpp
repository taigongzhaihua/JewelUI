#include <jewel/ui/controls/split_view.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"
#include "ui/page_host.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

constexpr std::string_view kContentHostPart = "PART_ContentHost";
constexpr std::string_view kPaneHostPart = "PART_PaneHost";
constexpr std::string_view kPaneBackdropPart = "PART_PaneBackdrop";
constexpr std::string_view kScrimPart = "PART_Scrim";

bool isOverlayMode(SplitViewMode mode) noexcept {
    return mode == SplitViewMode::Overlay || mode == SplitViewMode::CompactOverlay;
}

bool isCompactMode(SplitViewMode mode) noexcept {
    return mode == SplitViewMode::CompactOverlay || mode == SplitViewMode::CompactInline;
}

// 模板根：只是三个部件的容器，SplitView 自己按状态摆放它们；保留 Panel 以便模板
// 实例化时照常挂载部件。
class SplitViewStage final : public Panel {
public:
    SplitViewStage() noexcept = default;
    explicit SplitViewStage(Dispatcher& dispatcher) : Panel(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<SplitViewStage>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SplitViewStage)
};

// 面板背板：摆在遮罩与面板内容之间，画表面、内缘分隔线与浮层抬升；叠在内容区之上时
// 不会反过来被内容盖住。
class SplitViewPaneBackdrop final : public Control {
public:
    SplitViewPaneBackdrop() { focusable(false); }
    explicit SplitViewPaneBackdrop(Dispatcher& dispatcher) : Control(dispatcher) {
        focusable(false);
    }

    static TypeId typeTag() noexcept { return typeIdOf<SplitViewPaneBackdrop>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SplitViewPaneBackdrop)

    using Painter = std::function<void(PaintContext&, const Rect&)>;
    void setPainter(Painter painter) {
        painter_ = std::move(painter);
        invalidatePaint();
    }

protected:
    void paint(PaintContext& context) override {
        if (painter_) {
            painter_(context, localBounds());
        }
    }

private:
    Painter painter_;
};

// 浮层模式的遮罩：画面板后的 scrim，同时接住内容区的指针事件并触发轻触收起。
class SplitViewScrim final : public Control {
public:
    SplitViewScrim() { init(); }
    explicit SplitViewScrim(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<SplitViewScrim>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(SplitViewScrim)

    using Painter = std::function<void(PaintContext&, const Rect&)>;
    void setPainter(Painter painter) {
        painter_ = std::move(painter);
        invalidatePaint();
    }
    void setDismissHandler(std::function<void()> handler) { dismiss_ = std::move(handler); }

protected:
    void paint(PaintContext& context) override {
        if (painter_) {
            painter_(context, localBounds());
        }
    }

    void onPointerEvent(PointerEventArgs& args) override {
        if (args.phase != RoutingPhase::Target) {
            return;
        }
        if (args.action == PointerAction::Cancel) {
            if (!pressed_) {
                return;
            }
            pressed_ = false;
            releasePointer();
            args.handled = true;
            return;
        }
        if (args.button != PointerButton::Left) {
            return;
        }
        if (args.action == PointerAction::Down) {
            pressed_ = true;
            capturePointer();
            args.handled = true;
            return;
        }
        if (args.action == PointerAction::Up) {
            if (!pressed_) {
                return;
            }
            args.handled = true;
            const bool inside = localBounds().contains(args.position);
            pressed_ = false;
            releasePointer();
            if (inside && dismiss_) {
                dismiss_();
            }
        }
    }

private:
    void init() { focusable(false); }

    Painter painter_;
    std::function<void()> dismiss_;
    bool pressed_ = false;
};

} // namespace

class SplitView::Impl {
public:
    void ensureParts(SplitView& self) {
        if (paneHost != nullptr || !self.isAttached()) {
            return;
        }
        detail::TemplateAccess::applyTemplate(self);
    }

    void syncPaneSlot(SplitView& self) {
        if (paneHost == nullptr) {
            return;
        }
        if (paneSlot == PageHost::kNoSlot || !paneHost->hasSlot(paneSlot)) {
            paneSlot = paneHost->createSlot(self.pane_);
        } else {
            paneHost->updateSlot(paneSlot, self.pane_);
        }
        paneHost->activate(paneSlot);
    }

    void syncContentSlot(SplitView& self) {
        if (contentHost == nullptr) {
            return;
        }
        if (contentSlot == PageHost::kNoSlot || !contentHost->hasSlot(contentSlot)) {
            contentSlot = contentHost->createSlot(self.content_);
        } else {
            contentHost->updateSlot(contentSlot, self.content_);
        }
        contentHost->activate(contentSlot);
    }

    void bindSlots(SplitView& self) {
        syncPaneSlot(self);
        syncContentSlot(self);
    }

    std::unique_ptr<style::SplitViewVisual> visual;
    Widget* templateRoot = nullptr;
    PageHost* paneHost = nullptr;
    SplitViewPaneBackdrop* paneBackdrop = nullptr;
    PageHost* contentHost = nullptr;
    SplitViewScrim* scrim = nullptr;
    std::size_t paneSlot = PageHost::kNoSlot;
    std::size_t contentSlot = PageHost::kNoSlot;
};

SplitView::SplitView() : impl_(std::make_unique<Impl>()) { init(); }

SplitView::SplitView(Dispatcher& dispatcher)
    : Control(dispatcher), impl_(std::make_unique<Impl>()) {
    init();
}

SplitView::~SplitView() = default;

void SplitView::init() {
    focusable(false);
    impl_->visual = style::createSplitViewVisual(visualHost());
    paneProgress_.onChanged([this] { onPaneProgressChanged(); });
}

float SplitView::effectivePaneWidth() const noexcept {
    if (paneOpen_) {
        return openPaneLength_;
    }
    return isCompactMode(mode_) ? compactPaneLength_ : 0.0f;
}

float SplitView::currentPaneWidth() const noexcept {
    const float closed = isCompactMode(mode_) ? compactPaneLength_ : 0.0f;
    const float progress = std::clamp(paneProgress_.get(), 0.0f, 1.0f);
    return closed + (openPaneLength_ - closed) * progress;
}

void SplitView::animatePaneProgress() {
    const float target = paneOpen_ ? 1.0f : 0.0f;
    if (paneAnimation_.isValid()) {
        // 打断上一条开合动画时保留当前进度，新动画从当前位置继续。
        paneAnimation_.cancel();
    }
    const detail::AnimMotion motion = detail::motionOf(
        theme(), paneOpen_ ? style::MotionToken::StandardDecelerate
                           : style::MotionToken::StandardAccelerate);
    if (!(motion.duration > anim::Duration::zero())) {
        paneProgress_.set(target);
        return;
    }
    paneAnimation_ = animate(anim::tween(paneProgress_, target, motion.duration, motion.easing));
}

void SplitView::onPaneProgressChanged() {
    syncVisualState();
    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->invalidatePaint();
    }
    if (impl_->scrim != nullptr) {
        impl_->scrim->invalidatePaint();
    }
    invalidateMeasure();
    invalidatePaint();
}

SplitView& SplitView::mode(SplitViewMode value) {
    return static_cast<SplitView&>(setProperty(ModeKey, value));
}

void SplitView::writeMode(SplitViewMode value) {
    if (mode_ == value) {
        return;
    }
    mode_ = value;
    invalidatePresentation();
}

SplitView& SplitView::isPaneOpen(bool value) {
    return static_cast<SplitView&>(setProperty(IsPaneOpenKey, value));
}

void SplitView::writePaneOpen(bool value) {
    if (paneOpen_ == value) {
        return;
    }
    paneOpen_ = value;
    animatePaneProgress();
    invalidatePresentation();
}

SplitView& SplitView::openPaneLength(float value) {
    return static_cast<SplitView&>(setProperty(OpenPaneLengthKey, value));
}

void SplitView::writeOpenPaneLength(float value) {
    const float clamped = std::isfinite(value) && value > 0.0f ? value : 0.0f;
    if (openPaneLength_ == clamped) {
        return;
    }
    openPaneLength_ = clamped;
    invalidatePresentation();
}

SplitView& SplitView::compactPaneLength(float value) {
    return static_cast<SplitView&>(setProperty(CompactPaneLengthKey, value));
}

void SplitView::writeCompactPaneLength(float value) {
    const float clamped = std::isfinite(value) && value > 0.0f ? value : 0.0f;
    if (compactPaneLength_ == clamped) {
        return;
    }
    compactPaneLength_ = clamped;
    invalidatePresentation();
}

SplitView& SplitView::panePlacement(SplitViewPanePlacement value) {
    return static_cast<SplitView&>(setProperty(PanePlacementKey, value));
}

void SplitView::writePanePlacement(SplitViewPanePlacement value) {
    if (panePlacement_ == value) {
        return;
    }
    panePlacement_ = value;
    invalidatePresentation();
}

SplitView& SplitView::lightDismissEnabled(bool value) {
    return static_cast<SplitView&>(setProperty(LightDismissEnabledKey, value));
}

void SplitView::writeLightDismissEnabled(bool value) {
    if (lightDismissEnabled_ == value) {
        return;
    }
    lightDismissEnabled_ = value;
    invalidatePresentation();
}

SplitView& SplitView::pane(Element value) {
    return static_cast<SplitView&>(setProperty(PaneKey, std::move(value)));
}

void SplitView::writePane(Element value) {
    if (pane_ == value) {
        return;
    }
    pane_ = std::move(value);
    impl_->syncPaneSlot(*this);
    invalidateMeasure();
}

SplitView& SplitView::content(Element value) {
    return static_cast<SplitView&>(setProperty(ContentKey, std::move(value)));
}

void SplitView::writeContent(Element value) {
    if (content_ == value) {
        return;
    }
    content_ = std::move(value);
    impl_->syncContentSlot(*this);
    invalidateMeasure();
}

SplitView& SplitView::onPaneOpenChanged(PaneOpenHandler handler) {
    paneOpenChanged_ = std::move(handler);
    return *this;
}

std::shared_ptr<const detail::ElementPayload> SplitView::snapshotPayload() const {
    auto payload = std::make_shared<detail::SplitViewPayload>();
    payload->onPaneOpenChanged = paneOpenChanged_;
    return payload;
}

void SplitView::applyElement(const detail::ElementPayload& payload) {
    if (const auto* view = dynamic_cast<const detail::SplitViewPayload*>(&payload)) {
        paneOpenChanged_ = view->onPaneOpenChanged;
    }
}

void SplitView::syncVisualState() {
    const bool targetVisible = effectivePaneWidth() > 0.0f;
    const bool currentVisible = currentPaneWidth() > 0.0f;
    if (impl_->paneHost != nullptr) {
        const Visibility target = currentVisible ? Visibility::Visible : Visibility::Collapsed;
        if (impl_->paneHost->visibility() != target) {
            impl_->paneHost->visibility(target);
        }
        if (!targetVisible) {
            if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
                Widget* focused = router->focus().focused();
                for (Widget* node = focused; node != nullptr; node = node->parent()) {
                    if (node == impl_->paneHost) {
                        router->focus().clear();
                        break;
                    }
                }
            }
        }
    }
    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->visibility(currentVisible ? Visibility::Visible
                                                       : Visibility::Collapsed);
    }
    if (impl_->scrim != nullptr) {
        const float progress = std::clamp(paneProgress_.get(), 0.0f, 1.0f);
        const bool scrimVisible = lightDismissEnabled_ && isOverlayMode(mode_) && progress > 0.0f &&
                                  currentVisible;
        impl_->scrim->visibility(scrimVisible ? Visibility::Visible : Visibility::Collapsed);
        impl_->scrim->hitTestVisible(scrimVisible && paneOpen_ && isEnabled());
    }
}

void SplitView::invalidatePresentation() {
    syncVisualState();
    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->invalidatePaint();
    }
    if (impl_->scrim != nullptr) {
        impl_->scrim->invalidatePaint();
    }
    invalidateMeasure();
    invalidatePaint();
}

void SplitView::dismissPaneFromUser() {
    if (!isEnabled() || !lightDismissEnabled_ || !paneOpen_ || !isOverlayMode(mode_)) {
        return;
    }
    isPaneOpen(false);
    if (paneOpenChanged_) {
        paneOpenChanged_(false);
    }
}

ControlTemplate SplitView::buildDefaultTemplate() const {
    SplitViewStage stage;
    stage.children({
        Element(PageHost()).withPart(std::string(kContentHostPart)),
        Element(SplitViewScrim()).withPart(std::string(kScrimPart)),
        Element(SplitViewPaneBackdrop()).withPart(std::string(kPaneBackdropPart)),
        Element(PageHost()).withPart(std::string(kPaneHostPart)),
    });
    ControlTemplate tmpl{Element(stage)};
    tmpl.part(std::string(kContentHostPart), PageHost::typeTag());
    tmpl.part(std::string(kScrimPart), SplitViewScrim::typeTag());
    tmpl.part(std::string(kPaneBackdropPart), SplitViewPaneBackdrop::typeTag());
    tmpl.part(std::string(kPaneHostPart), PageHost::typeTag());
    return tmpl;
}

void SplitView::onApplyTemplate() {
    impl_->contentHost = part<PageHost>(kContentHostPart);
    impl_->paneHost = part<PageHost>(kPaneHostPart);
    impl_->paneBackdrop = part<SplitViewPaneBackdrop>(kPaneBackdropPart);
    impl_->scrim = part<SplitViewScrim>(kScrimPart);
    impl_->templateRoot = children().empty() ? nullptr : children().front().get();
    impl_->paneSlot = PageHost::kNoSlot;
    impl_->contentSlot = PageHost::kNoSlot;

    if (impl_->paneBackdrop != nullptr) {
        impl_->paneBackdrop->setPainter([this](PaintContext& context, const Rect& bounds) {
            style::SplitViewView view{
                .theme = theme(),
                .bounds = bounds,
                .dpiScale = dpiScale(),
                .paneOnRight = panePlacement_ == SplitViewPanePlacement::Right,
                .overlay = isOverlayMode(mode_),
                .reveal = std::clamp(paneProgress_.get(), 0.0f, 1.0f),
            };
            impl_->visual->paintPane(context, view);
        });
        impl_->paneBackdrop->clipToBounds(true);
    }
    if (impl_->paneHost != nullptr) {
        impl_->paneHost->clipToBounds(true);
    }
    if (impl_->scrim != nullptr) {
        impl_->scrim->setPainter([this](PaintContext& context, const Rect& bounds) {
            style::SplitViewView view{
                .theme = theme(),
                .bounds = bounds,
                .dpiScale = dpiScale(),
                .paneOnRight = panePlacement_ == SplitViewPanePlacement::Right,
                .overlay = isOverlayMode(mode_),
                .reveal = std::clamp(paneProgress_.get(), 0.0f, 1.0f),
            };
            impl_->visual->paintScrim(context, view);
        });
        impl_->scrim->setDismissHandler([this] { dismissPaneFromUser(); });
    }
    impl_->bindSlots(*this);
    syncVisualState();
}

Size SplitView::measure(Size availableSize) {
    impl_->ensureParts(*this);
    syncVisualState();
    const Size inner = contentConstraint(availableSize);
    const bool overlay = isOverlayMode(mode_);
    const float paneWidth = currentPaneWidth();
    const bool paneVisible = paneWidth > 0.0f && impl_->paneHost != nullptr;

    Size paneDesired;
    if (paneVisible) {
        paneDesired = detail::measureWidget(*impl_->paneHost, Size{paneWidth, inner.height});
    }

    float contentAvailable = inner.width;
    if (paneVisible && !overlay && std::isfinite(contentAvailable)) {
        contentAvailable = (std::max)(contentAvailable - paneWidth, 0.0f);
    }
    Size contentDesired;
    if (impl_->contentHost != nullptr) {
        contentDesired = detail::measureWidget(*impl_->contentHost,
                                                Size{contentAvailable, inner.height});
    }
    if (impl_->paneBackdrop != nullptr) {
        detail::measureWidget(*impl_->paneBackdrop, Size{paneWidth, inner.height});
    }
    if (impl_->scrim != nullptr) {
        detail::measureWidget(*impl_->scrim, inner);
    }

    Size desired = contentDesired;
    if (paneVisible) {
        if (!overlay) {
            desired.width += paneWidth;
        }
        desired.height = (std::max)(desired.height, paneDesired.height);
    }
    return desired;
}

void SplitView::arrange(Rect finalRect) {
    (void)finalRect;
    impl_->ensureParts(*this);
    const Rect content = contentSlot();
    if (impl_->templateRoot != nullptr) {
        detail::arrangeWidget(*impl_->templateRoot, content);
    }
    const float width = (std::max)(content.width, 0.0f);
    const float height = (std::max)(content.height, 0.0f);
    const bool overlay = isOverlayMode(mode_);
    const float paneWidth = (std::min)((std::max)(currentPaneWidth(), 0.0f), width);
    const bool paneVisible = paneWidth > 0.0f && impl_->paneHost != nullptr;

    const Rect local{0.0f, 0.0f, width, height};
    Rect contentRect = local;
    Rect paneRect{};
    if (paneVisible) {
        if (panePlacement_ == SplitViewPanePlacement::Left) {
            paneRect = Rect{0.0f, 0.0f, paneWidth, height};
        } else {
            paneRect = Rect{width - paneWidth, 0.0f, paneWidth, height};
        }
        if (!overlay) {
            if (panePlacement_ == SplitViewPanePlacement::Left) {
                contentRect = Rect{paneWidth, 0.0f, (std::max)(width - paneWidth, 0.0f), height};
            } else {
                contentRect = Rect{0.0f, 0.0f, (std::max)(width - paneWidth, 0.0f), height};
            }
        }
    }

    if (impl_->contentHost != nullptr) {
        detail::arrangeWidget(*impl_->contentHost, contentRect);
    }
    if (impl_->scrim != nullptr && impl_->scrim->isVisible()) {
        detail::arrangeWidget(*impl_->scrim, local);
    }
    if (paneVisible) {
        if (impl_->paneBackdrop != nullptr) {
            detail::arrangeWidget(*impl_->paneBackdrop, paneRect);
        }
        detail::arrangeWidget(*impl_->paneHost, paneRect);
    }
}

void SplitView::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.handled || args.action != KeyAction::Down ||
        args.phase != RoutingPhase::Bubble || args.code != KeyCode::Escape) {
        return;
    }
    if (!lightDismissEnabled_ || !paneOpen_ || !isOverlayMode(mode_)) {
        return;
    }
    args.handled = true;
    dismissPaneFromUser();
}

void SplitView::onEnabledChanged(bool enabled) {
    Control::onEnabledChanged(enabled);
    syncVisualState();
    invalidatePaint();
}

void SplitView::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, ModeKey, mode_);
    addProperty(properties, IsPaneOpenKey, paneOpen_);
    addProperty(properties, OpenPaneLengthKey, openPaneLength_);
    addProperty(properties, CompactPaneLengthKey, compactPaneLength_);
    addProperty(properties, PanePlacementKey, panePlacement_);
    addProperty(properties, LightDismissEnabledKey, lightDismissEnabled_);
    addProperty(properties, PaneKey, pane_);
    addProperty(properties, ContentKey, content_);
}

} // namespace jewel
