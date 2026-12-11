#include <jewel/ui/controls/card.hpp>

#include <jewel/ui/layout.hpp>

#include <optional>
#include <utility>

namespace jewel {

namespace {

// MD3 卡片的内容内边距：m3.material.io 给的默认留白是 16 DIP。
constexpr float kDefaultPadding = 16.0f;

} // namespace

Card::Card() {
    // 纯容器：Tab 不该停在它上面，它也没有悬停/按下可言。
    focusable(false);
    padding(Thickness::all(kDefaultPadding));
}

Card::Card(Element content) : Card() {
    ContentControl::content(std::move(content));
}

Card::Card(Dispatcher& dispatcher) : ContentControl(dispatcher) {
    focusable(false);
    padding(Thickness::all(kDefaultPadding));
}

Card& Card::variant(std::string value) {
    setProperty(VariantKey, std::move(value));
    return *this;
}

void Card::writeVariant(std::string value) {
    if (variant_ == value) {
        return;
    }
    variant_ = std::move(value);
    // 样式名可能改变内边距（别的包也许会），因此一律重新测量。
    invalidateMeasure();
}

style::CardView Card::view() const {
    return style::CardView{
        .theme = theme(),
        .bounds = localBounds(),
        // 样式名原样交给包：框架不认识 "filled" 这些名字，也就不该替包解释。
        .variant = variant_,
    };
}

Size Card::measure(Size availableSize) {
    std::optional<Size> measured;
    if (content().isValid()) {
        // 内容自带尺寸；卡片只负责内边距与外观实现自己的最小尺寸。
        const Size content = ContentControl::measure(availableSize);
        const Thickness pad = padding();
        measured = Size{content.width + pad.left + pad.right,
                        content.height + pad.top + pad.bottom};
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void Card::paint(PaintContext& context) { visual_->paint(context, view()); }

void Card::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, VariantKey, variant_);
}

} // namespace jewel
