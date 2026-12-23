#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/paint_context.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/paint_internal.hpp"

namespace jewel {

namespace {

using detail::PaintRecorder;

// 把标量裁剪到 0–1，并把 NaN 映射为“不透明”，使损坏的动画不会让控件消失。
float clampOpacity(float opacity) {
    if (!std::isfinite(opacity)) {
        return 1.0f;
    }
    return std::clamp(opacity, 0.0f, 1.0f);
}

// 追加一条指令并保持块记账同步。与最内层打开块不匹配的 pop 会被丢弃，
// 因此显示列表总能用单个栈重放。
void appendCommand(PaintRecorder& recorder, PaintCommand command) {
    switch (command.kind) {
    case PaintCommandKind::PushClip: {
        const Rect shapeBounds = command.shape.transformed(command.transform).bounds();
        recorder.clips.push_back(shapeBounds.intersected(recorder.clipBounds()));
        recorder.blocks.push_back(command.kind);
        recorder.maxClipDepth = std::max(recorder.maxClipDepth, recorder.clips.size());
        break;
    }
    case PaintCommandKind::PopClip: {
        if (recorder.blocks.empty() || recorder.blocks.back() != PaintCommandKind::PushClip) {
            return;
        }
        recorder.blocks.pop_back();
        recorder.clips.pop_back();
        break;
    }
    case PaintCommandKind::PushLayer: {
        recorder.blocks.push_back(command.kind);
        recorder.maxLayerDepth = std::max(recorder.maxLayerDepth, recorder.layerDepth());
        break;
    }
    case PaintCommandKind::PopLayer: {
        if (recorder.blocks.empty() || recorder.blocks.back() != PaintCommandKind::PushLayer) {
            return;
        }
        recorder.blocks.pop_back();
        break;
    }
    default:
        if (recorder.trackDamage) {
            recorder.addDamage(detail::PaintAccess::commandBounds(command));
        }
        break;
    }
    recorder.commands.push_back(std::move(command));
}

void appendBlock(PaintRecorder& recorder,
                 PaintCommandKind kind,
                 float opacity = 1.0f,
                 float blurRadius = 0.0f) {
    PaintCommand command;
    command.kind = kind;
    command.opacity = clampOpacity(opacity);
    command.blurRadius = std::max(blurRadius, 0.0f);
    command.transform = recorder.transform();
    appendCommand(recorder, std::move(command));
}

} // namespace

namespace detail {

// 绘制指令可能触及的矩形区域，位于记录器空间。
Rect paintCommandBounds(const PaintCommand& command) {
    switch (command.kind) {
    case PaintCommandKind::Shape: {
        Rect bounds = command.shape.transformed(command.transform).bounds();
        if (command.stroked) {
            // 描边跨在轮廓上（还可能被整体外扩），因此向外伸出"偏移 + 半个线宽"。
            const float padding = command.stroke.outerExtent();
            bounds = Rect{bounds.x - padding,
                          bounds.y - padding,
                          bounds.width + 2.0f * padding,
                          bounds.height + 2.0f * padding};
        }
        return bounds;
    }
    case PaintCommandKind::Border: {
        Rect bounds = command.shape.transformed(command.transform).bounds();
        // 四边宽度可以不同，按最宽的一条向外扩一半。
        float widest = 0.0f;
        for (const BorderEdge edge :
             {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
            widest = (std::max)(widest, command.border.edge(edge).effectiveWidth());
        }
        const float padding = widest * 0.5f;
        return Rect{bounds.x - padding,
                    bounds.y - padding,
                    bounds.width + 2.0f * padding,
                    bounds.height + 2.0f * padding};
    }
    case PaintCommandKind::Shadow: {
        Rect bounds = command.shape.transformed(command.transform).bounds();
        // 阴影可能偏移到形状之外，并按过渡半径向外扩张。
        const float grow = (std::max)(command.shadow.blurRadius, 0.0f);
        return Rect{bounds.x - grow + command.shadow.offset.x,
                    bounds.y - grow + command.shadow.offset.y,
                    bounds.width + 2.0f * grow,
                    bounds.height + 2.0f * grow};
    }
    case PaintCommandKind::Text:
        if (command.text.empty()) {
            return Rect{};
        }
        return command.transform.transformBounds(
            Rect{command.origin.x, command.origin.y, command.text.width(), command.text.height()});
    default:
        return Rect{};
    }
}

} // namespace detail

PaintContext::PaintContext() noexcept : recorder_(std::make_shared<detail::PaintRecorder>()) {}

PaintContext::PaintContext(Size targetSize, float dpiScale)
    : PaintContext(targetSize, dpiScale, DisplayListKey{}) {}

PaintContext::PaintContext(Size targetSize, float dpiScale, DisplayListKey key)
    : recorder_(std::make_shared<detail::PaintRecorder>()) {
    recorder_->targetSize = targetSize;
    recorder_->dpiScale = dpiScale > 0.0f ? dpiScale : 1.0f;
    recorder_->key = key;
}

PaintContext::~PaintContext() = default;

PaintContext::PaintContext(PaintContext&&) noexcept = default;

PaintContext& PaintContext::operator=(PaintContext&&) noexcept = default;

Size PaintContext::targetSize() const noexcept {
    return recorder_ != nullptr ? recorder_->targetSize : Size{};
}

float PaintContext::dpiScale() const noexcept {
    return recorder_ != nullptr ? recorder_->dpiScale : 1.0f;
}

void PaintContext::drawShape(const Shape& shape, const Brush& fill) {
    if (recorder_ == nullptr || shape.isEmpty() || fill.isNone()) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::Shape;
    command.shape = shape;
    command.brush = fill;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::drawShape(const Shape& shape, const Brush& fill, const StrokeStyle& stroke) {
    if (recorder_ == nullptr || shape.isEmpty()) {
        return;
    }
    const bool stroked = !stroke.isEmpty();
    if (fill.isNone() && !stroked) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::Shape;
    command.shape = shape;
    command.brush = fill;
    command.stroke = stroke;
    command.stroked = stroked;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::drawShadow(const Shape& shape, const ShadowStyle& shadow) {
    if (recorder_ == nullptr || shape.isEmpty() || shadow.isEmpty()) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::Shadow;
    command.shape = shape;
    command.shadow = shadow;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::drawBorder(const Shape& shape, const BorderStyle& border) {
    if (recorder_ == nullptr || shape.isEmpty() || border.isEmpty()) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::Border;
    command.shape = shape;
    command.border = border;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::drawText(const TextLayout& layout, Point origin, const Brush& brush) {
    if (recorder_ == nullptr || layout.empty()) {
        return;
    }
    // An empty brush means "inherit": the layout carries the foreground its style
    // declared, and only when that is empty as well is there nothing to paint.
    const Brush& paint = brush.isNone() ? layout.foreground() : brush;
    if (paint.isNone()) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::Text;
    command.text = layout;
    command.origin = origin;
    command.brush = paint;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::drawText(const TextLayout& layout, Point origin) {
    drawText(layout, origin, layout.foreground());
}

void PaintContext::pushClip(const Shape& shape) {
    if (recorder_ == nullptr) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::PushClip;
    command.shape = shape;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::pushClip(const Rect& bounds) {
    if (recorder_ == nullptr) {
        return;
    }
    PaintCommand command;
    command.kind = PaintCommandKind::PushClip;
    command.shape = rectShape(bounds);
    command.scissorOnly = true;
    command.transform = recorder_->transform();
    appendCommand(*recorder_, std::move(command));
}

void PaintContext::popClip() {
    if (recorder_ == nullptr) {
        return;
    }
    appendBlock(*recorder_, PaintCommandKind::PopClip);
}

void PaintContext::pushLayer(float opacity, float blurRadius) {
    if (recorder_ == nullptr) {
        return;
    }
    appendBlock(*recorder_, PaintCommandKind::PushLayer, opacity, blurRadius);
}

void PaintContext::popLayer() {
    if (recorder_ == nullptr) {
        return;
    }
    appendBlock(*recorder_, PaintCommandKind::PopLayer);
}

Transform2D PaintContext::transform() const noexcept {
    return recorder_ != nullptr ? recorder_->transform() : Transform2D::identity();
}

Rect PaintContext::clipBounds() const noexcept {
    return recorder_ != nullptr ? recorder_->clipBounds() : Rect{};
}

std::size_t PaintContext::clipDepth() const noexcept {
    return recorder_ != nullptr ? recorder_->clipDepth() : 0;
}

std::size_t PaintContext::layerDepth() const noexcept {
    return recorder_ != nullptr ? recorder_->layerDepth() : 0;
}

void detail::PaintAccess::closeBlocks(PaintContext& context) {
    if (!context.recorder_) {
        return;
    }
    PaintRecorder& recorder = *context.recorder_;
    // A paint that left a clip or layer open would otherwise leak into the next
    // recording; closing in reverse keeps the list replayable.
    while (!recorder.blocks.empty()) {
        const PaintCommandKind kind = recorder.blocks.back();
        recorder.blocks.pop_back();
        PaintCommand command;
        command.kind = kind == PaintCommandKind::PushClip ? PaintCommandKind::PopClip
                                                          : PaintCommandKind::PopLayer;
        command.transform = recorder.transform();
        recorder.commands.push_back(std::move(command));
        if (kind == PaintCommandKind::PushClip && !recorder.clips.empty()) {
            recorder.clips.pop_back();
        }
    }
}

DisplayList PaintContext::finish() {
    DisplayList list;
    if (recorder_ == nullptr) {
        return list;
    }
    detail::PaintAccess::closeBlocks(*this);
    PaintRecorder& recorder = *recorder_;
    auto data = std::make_shared<detail::DisplayListData>();
    data->commands = std::move(recorder.commands);
    data->key = recorder.key;
    data->damage = recorder.hasDamage ? recorder.damage : Rect{};
    data->maxClipDepth = recorder.maxClipDepth;
    data->maxLayerDepth = recorder.maxLayerDepth;
    for (const PaintCommand& command : data->commands) {
        if (command.kind == PaintCommandKind::Shape || command.kind == PaintCommandKind::Text ||
            command.kind == PaintCommandKind::Border) {
            ++data->drawCount;
        }
    }
    recorder.commands.clear();
    recorder.hasDamage = false;
    recorder.damage = Rect{};
    list.data_ = std::move(data);
    return list;
}

namespace detail {

void PaintAccess::pushTransform(PaintContext& context, const Transform2D& transform) {
    if (context.recorder_ == nullptr) {
        return;
    }
    context.recorder_->transforms.push_back(context.recorder_->transform().then(transform));
}

void PaintAccess::popTransform(PaintContext& context) {
    if (context.recorder_ == nullptr || context.recorder_->transforms.size() <= 1) {
        return;
    }
    context.recorder_->transforms.pop_back();
}

void PaintAccess::setDamageTracking(PaintContext& context, bool track) {
    if (context.recorder_ == nullptr) {
        return;
    }
    context.recorder_->trackDamage = track;
    if (!track) {
        context.recorder_->damage = Rect{};
        context.recorder_->hasDamage = false;
    }
}

void PaintAccess::play(PaintContext& context,
                       const DisplayList& list,
                       const Transform2D& transform,
                       float opacity) {
    if (context.recorder_ == nullptr || list.data_ == nullptr || list.data_->commands.empty()) {
        return;
    }
    PaintRecorder& recorder = *context.recorder_;
    const float groupOpacity = clampOpacity(opacity);
    const bool layered = groupOpacity < 1.0f;
    if (layered) {
        appendBlock(recorder, PaintCommandKind::PushLayer, groupOpacity);
    }
    recorder.transforms.push_back(recorder.transform().then(transform));
    if (recorder.trackDamage && !list.data_->damage.isEmpty()) {
        recorder.addDamage(recorder.transform().transformBounds(list.data_->damage));
    }
    for (const PaintCommand& command : list.data_->commands) {
        PaintCommand copy = command;
        copy.transform = recorder.transform().then(command.transform);
        appendCommand(recorder, std::move(copy));
    }
    recorder.transforms.pop_back();
    if (layered) {
        appendBlock(recorder, PaintCommandKind::PopLayer);
    }
}

void PaintAccess::reserve(PaintContext& context, std::size_t commands) {
    if (context.recorder_ == nullptr) {
        return;
    }
    context.recorder_->commands.reserve(commands);
}

Rect PaintAccess::commandBounds(const PaintCommand& command) {
    return paintCommandBounds(command);
}

void PaintContextVisitor::pushTransform(const Transform2D& localToParent) {
    PaintAccess::pushTransform(context_, localToParent);
}

void PaintContextVisitor::popTransform() {
    PaintAccess::popTransform(context_);
}

void PaintContextVisitor::pushClip(const Shape& shape, bool scissorOnly) {
    if (scissorOnly) {
        context_.pushClip(shape.bounds());
        return;
    }
    context_.pushClip(shape);
}

void PaintContextVisitor::popClip() {
    context_.popClip();
}

void PaintContextVisitor::pushLayer(float opacity, float blurRadius) {
    context_.pushLayer(opacity, blurRadius);
}

void PaintContextVisitor::popLayer() {
    context_.popLayer();
}

void PaintContextVisitor::play(const DisplayList& list) {
    PaintAccess::play(context_, list, Transform2D::identity());
}

} // namespace detail
} // namespace jewel
