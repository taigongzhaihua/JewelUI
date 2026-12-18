#include <jewel/ui/controls/expander.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/style/control_visual.hpp>
#include <jewel/ui/control_paint.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_part.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

#include "ui/element_payloads.hpp"
#include "ui/input_internal.hpp"
#include "ui/page_host.hpp"
#include "ui/templates/template_instantiation.hpp"
#include "ui/widget_internal.hpp"

namespace jewel {
namespace {

constexpr std::string_view kSurfacePart = "PART_Surface";
constexpr std::string_view kContentHostPart = "PART_ContentHost";
constexpr float kUnbounded = std::numeric_limits<float>::infinity();

// 模板根：只是表面绘制件与内容宿主的容器；控件自己按展开进度摆放它们。
class ExpanderStage final : public Panel {
public:
    ExpanderStage() noexcept = default;
    explicit ExpanderStage(Dispatcher& dispatcher) : Panel(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<ExpanderStage>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ExpanderStage)

protected:
    // 模板根只承载部件，不自己接住指针；标题区域的命中归 Expander 本身。
    bool hitTestCore(Point localPoint, const HitTestOptions& options,
                     HitTestResult& result) const override {
        (void)localPoint;
        (void)options;
        (void)result;
        return false;
    }
};

// 展开器表面：交给设计包绘制容器、标题、箭头、状态反馈与焦点环。
class ExpanderSurface final : public Control {
public:
    ExpanderSurface() { init(); }
    explicit ExpanderSurface(Dispatcher& dispatcher) : Control(dispatcher) { init(); }

    static TypeId typeTag() noexcept { return typeIdOf<ExpanderSurface>(); }
    TypeId typeId() const noexcept override { return typeTag(); }
    JEWEL_INSTANCE_FACTORY(ExpanderSurface)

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
    void init() {
        focusable(false);
        hitTestVisible(false);
    }

    Painter painter_;
};

} // namespace

class Expander::Impl {
public:
    void ensureParts(Expander& self) {
        if (contentHost != nullptr || !self.isAttached()) {
            return;
        }
        detail::TemplateAccess::applyTemplate(self);
    }

    void syncContentSlot(Expander& self) {
        if (contentHost == nullptr) {
            return;
        }
        if (self.content_.isValid()) {
            if (contentSlot == PageHost::kNoSlot || !contentHost->hasSlot(contentSlot)) {
                contentSlot = contentHost->createSlot(self.content_);
            } else {
                contentHost->updateSlot(contentSlot, self.content_);
            }
        } else {
            if (contentSlot != PageHost::kNoSlot) {
                contentHost->releaseSlot(contentSlot);
                contentSlot = PageHost::kNoSlot;
            }
            contentHost->activate(PageHost::kNoSlot);
        }
    }

    Widget* templateRoot = nullptr;
    ExpanderSurface* surface = nullptr;
    PageHost* contentHost = nullptr;
    std::size_t contentSlot = PageHost::kNoSlot;
};

Expander::Expander() : impl_(std::make_unique<Impl>()) { init(); }

Expander::Expander(std::string header)
    : header_(std::move(header)), impl_(std::make_unique<Impl>()) {
    init();
}

Expander::Expander(std::string header, Element content)
    : header_(std::move(header)), content_(std::move(content)),
      impl_(std::make_unique<Impl>()) {
    init();
}

Expander::Expander(Dispatcher& dispatcher)
    : Control(dispatcher), impl_(std::make_unique<Impl>()) {
    init();
}

Expander::~Expander() = default;

void Expander::init() {
    focusable(true);
    focusOnPress(false);
    clipToBounds(true);
    reveal_.onChanged([this] { onRevealChanged(); });
    reveal_.set(expanded_ ? 1.0f : 0.0f);
}

Expander& Expander::header(std::string value) {
    return static_cast<Expander&>(setProperty(HeaderKey, std::move(value)));
}

void Expander::writeHeader(std::string value) {
    if (header_ == value) {
        return;
    }
    header_ = std::move(value);
    invalidateMeasure();
    refreshVisual();
}

Expander& Expander::content(Element value) {
    return static_cast<Expander&>(setProperty(ContentKey, std::move(value)));
}

void Expander::writeContent(Element value) {
    if (content_ == value) {
        return;
    }
    content_ = std::move(value);
    syncContentSlot();
    syncContentActivation();
    invalidateMeasure();
    refreshVisual();
}

Expander& Expander::isExpanded(bool value) {
    return static_cast<Expander&>(setProperty(IsExpandedKey, value));
}

void Expander::writeExpanded(bool value) {
    if (expanded_ == value) {
        return;
    }
    expanded_ = value;
    animateReveal();
    refreshVisual();
    invalidateMeasure();
    invalidatePaint();
}

Expander& Expander::expandDirection(ExpanderExpandDirection value) {
    return static_cast<Expander&>(setProperty(ExpandDirectionKey, value));
}

void Expander::writeExpandDirection(ExpanderExpandDirection value) {
    if (expandDirection_ == value) {
        return;
    }
    expandDirection_ = value;
    refreshVisual();
    invalidateMeasure();
    invalidatePaint();
}

void Expander::toggle() {
    const bool next = !expanded_;
    isExpanded(next);
    ExpandedHandler handler = expandedChanged_;
    if (handler) {
        handler(expanded_);
    }
}

Expander& Expander::onExpandedChanged(ExpandedHandler handler) {
    expandedChanged_ = std::move(handler);
    return *this;
}

void Expander::toggleFromUser() {
    if (!isEnabled()) {
        return;
    }
    toggle();
}

style::ExpanderView Expander::view() const {
    return style::ExpanderView{
        .theme = theme(),
        .bounds = localBounds(),
        .dpiScale = dpiScale(),
        .header = header_,
        .enabled = isEnabled(),
        .hovered = hovered_,
        .pressed = pressed_,
        .focused = isFocused(),
        .expanded = expanded_,
        .expandsUp = expandDirection_ == ExpanderExpandDirection::Up,
        .hasContent = content_.isValid(),
        .reveal = std::clamp(reveal_.get(), 0.0f, 1.0f),
        .headerExtent = headerExtent_,
    };
}

Rect Expander::headerRect() const {
    const Rect slot = contentSlot();
    const float height = (std::min)((std::max)(headerExtent_, 0.0f),
                                    (std::max)(slot.height, 0.0f));
    if (expandDirection_ == ExpanderExpandDirection::Up) {
        return Rect{slot.x, slot.y + (std::max)(slot.height - height, 0.0f), slot.width, height};
    }
    return Rect{slot.x, slot.y, slot.width, height};
}

void Expander::animateReveal() {
    const float target = expanded_ ? 1.0f : 0.0f;
    if (revealAnimation_.isValid()) {
        revealAnimation_.cancel();
    }
    if (reveal_.get() == target) {
        return;
    }
    const detail::AnimMotion motion = detail::motionOf(
        theme(), expanded_ ? style::MotionToken::StandardDecelerate
                           : style::MotionToken::StandardAccelerate);
    if (!(motion.duration > anim::Duration::zero())) {
        reveal_.set(target);
        return;
    }
    revealAnimation_ = animate(anim::tween(reveal_, target, motion.duration, motion.easing));
}

void Expander::onRevealChanged() {
    syncContentActivation();
    refreshVisual();
    invalidateMeasure();
    invalidatePaint();
}

void Expander::syncContentSlot() {
    impl_->ensureParts(*this);
    impl_->syncContentSlot(*this);
}

void Expander::syncContentActivation() {
    if (impl_ == nullptr || impl_->contentHost == nullptr ||
        impl_->contentSlot == PageHost::kNoSlot) {
        return;
    }
    if (reveal_.get() > 0.0f) {
        impl_->contentHost->activate(impl_->contentSlot);
    } else {
        impl_->contentHost->activate(PageHost::kNoSlot);
    }
}

void Expander::refreshVisual() {
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->surface != nullptr) {
        impl_->surface->invalidatePaint();
    }
    visual_->stateChanged(view());
    invalidatePaint();
}

void Expander::onApplyTemplate() {
    impl_->templateRoot = children().empty() ? nullptr : children().front().get();
    impl_->surface = part<ExpanderSurface>(kSurfacePart);
    impl_->contentHost = part<PageHost>(kContentHostPart);
    impl_->contentSlot = PageHost::kNoSlot;

    if (impl_->surface != nullptr) {
        impl_->surface->setPainter([this](PaintContext& context, const Rect& bounds) {
            style::ExpanderView snapshot = view();
            snapshot.bounds = bounds;
            visual_->paint(context, snapshot);
        });
    }
    if (impl_->contentHost != nullptr) {
        impl_->contentHost->clipToBounds(true);
    }
    headerExtent_ = visual_->measureHeader(view(), Size{}).height;
    syncContentSlot();
    syncContentActivation();
    refreshVisual();
    invalidateMeasure();
}

ControlTemplate Expander::buildDefaultTemplate() const {
    ExpanderStage stage;
    stage.children({
        Element(ExpanderSurface()).withPart(std::string(kSurfacePart)),
        Element(PageHost()).withPart(std::string(kContentHostPart)),
    });
    ControlTemplate tmpl{Element(stage)};
    tmpl.part(std::string(kSurfacePart), ExpanderSurface::typeTag());
    tmpl.part(std::string(kContentHostPart), PageHost::typeTag());
    return tmpl;
}

void Expander::collectProperties(std::vector<PropertyEntry>& properties) const {
    Control::collectProperties(properties);
    addProperty(properties, HeaderKey, header_);
    addProperty(properties, ContentKey, content_);
    addProperty(properties, IsExpandedKey, expanded_);
    addProperty(properties, ExpandDirectionKey, expandDirection_);
}

void Expander::applyCommand(const Command& command) {
    if (!command) {
        return;
    }
    onExpandedChanged([command](bool) { command(); });
}

std::shared_ptr<const detail::ElementPayload> Expander::snapshotPayload() const {
    auto payload = std::make_shared<detail::ExpanderPayload>();
    payload->onExpandedChanged = expandedChanged_;
    return payload;
}

void Expander::applyElement(const detail::ElementPayload& payload) {
    if (const auto* value = dynamic_cast<const detail::ExpanderPayload*>(&payload);
        value != nullptr) {
        expandedChanged_ = value->onExpandedChanged;
    }
}

Size Expander::measure(Size availableSize) {
    impl_->ensureParts(*this);
    const Size inner = contentConstraint(availableSize);
    style::ExpanderView snapshot = view();
    const Size headerSize = visual_->measureHeader(snapshot, inner);
    headerExtent_ = (std::max)(headerSize.height, 0.0f);

    const Thickness pad = visual_->contentPadding(view());
    const bool hasContent = content_.isValid() && impl_->contentHost != nullptr;
    Size contentDesired;
    if (hasContent && reveal_.get() > 0.0f &&
        impl_->contentHost->activeSlot() != PageHost::kNoSlot) {
        const float contentWidth =
            std::isfinite(inner.width)
                ? (std::max)(inner.width - pad.left - pad.right, 0.0f)
                : kUnbounded;
        contentDesired =
            detail::measureWidget(*impl_->contentHost, Size{contentWidth, kUnbounded});
    }
    contentHeight_ = contentDesired.height;

    const float bodyHeight =
        hasContent ? pad.top + contentHeight_ + pad.bottom : 0.0f;
    const float reveal = std::clamp(reveal_.get(), 0.0f, 1.0f);
    float width = headerSize.width;
    if (hasContent && reveal > 0.0f) {
        width = (std::max)(width, contentDesired.width + pad.left + pad.right);
    }
    if (std::isfinite(inner.width)) {
        width = (std::min)(width, (std::max)(inner.width, 0.0f));
    }
    return Size{(std::max)(width, 0.0f), headerExtent_ + reveal * bodyHeight};
}

void Expander::arrange(Rect finalRect) {
    (void)finalRect;
    impl_->ensureParts(*this);
    const Rect slot = contentSlot();
    const float width = (std::max)(slot.width, 0.0f);
    const float height = (std::max)(slot.height, 0.0f);
    const Rect local{0.0f, 0.0f, width, height};

    if (impl_->templateRoot != nullptr) {
        detail::arrangeWidget(*impl_->templateRoot, slot);
    }
    if (impl_->surface != nullptr) {
        detail::arrangeWidget(*impl_->surface, local);
    }
    if (impl_->contentHost != nullptr && impl_->contentSlot != PageHost::kNoSlot) {
        const Thickness pad = visual_->contentPadding(view());
        const float contentWidth = (std::max)(width - pad.left - pad.right, 0.0f);
        const float bodyVisible = (std::max)(height - headerExtent_, 0.0f);
        const float y = expandDirection_ == ExpanderExpandDirection::Up
                            ? bodyVisible - pad.bottom - contentHeight_
                            : headerExtent_ + pad.top;
        detail::arrangeWidget(*impl_->contentHost,
                              Rect{pad.left, y, contentWidth, contentHeight_});
    }
}

void Expander::onPointerEvent(PointerEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target) {
        return;
    }
    const bool inHeader = headerRect().contains(args.position);
    if (args.action == PointerAction::Enter || args.action == PointerAction::Move) {
        if (!pressed_ && hovered_ != inHeader) {
            hovered_ = inHeader;
            refreshVisual();
        }
        return;
    }
    if (args.action == PointerAction::Leave) {
        if (hovered_) {
            hovered_ = false;
            refreshVisual();
        }
        return;
    }
    if (args.action == PointerAction::Cancel) {
        if (pressed_ || hovered_) {
            pressed_ = false;
            hovered_ = false;
            visual_->released(view());
            refreshVisual();
        }
        args.handled = true;
        return;
    }
    if (args.button != PointerButton::Left) {
        return;
    }
    if (args.action == PointerAction::Down) {
        if (!inHeader) {
            return;
        }
        pressed_ = true;
        hovered_ = true;
        visual_->pressed(view(), args.position);
        refreshVisual();
        args.handled = true;
        return;
    }
    if (args.action == PointerAction::Up) {
        if (!pressed_) {
            return;
        }
        const bool inside = inHeader;
        pressed_ = false;
        hovered_ = inside;
        visual_->released(view());
        refreshVisual();
        args.handled = true;
        if (inside) {
            toggleFromUser();
        }
    }
}

void Expander::onKeyEvent(KeyEventArgs& args) {
    if (!isEnabled() || args.phase != RoutingPhase::Target || args.action != KeyAction::Down) {
        return;
    }
    if (args.code == KeyCode::Space || args.code == KeyCode::Enter) {
        toggleFromUser();
        args.handled = true;
    }
}

void Expander::onFocusChanged(FocusEventArgs& args) {
    Control::onFocusChanged(args);
    refreshVisual();
}

void Expander::onEnabledChanged(bool enabled) {
    Control::onEnabledChanged(enabled);
    if (!enabled) {
        hovered_ = false;
        pressed_ = false;
        if (InputRouter* router = detail::InputAccess::router(*this); router != nullptr) {
            Widget* focused = router->focus().focused();
            for (Widget* node = focused; node != nullptr; node = node->parent()) {
                if (node == this) {
                    (void)router->focus().clear();
                    break;
                }
            }
        }
    }
    refreshVisual();
}

} // namespace jewel
