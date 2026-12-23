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
    setProperty(VariantProperty, std::move(value));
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
    // 挂载后的内容住在 `children()` 里：元素通道的 `content()` 只在声明式构建期非空，
    // 协调器挂载写的是子列表。因此按子控件测量（与 `Border` 同一条路），内边距留给
    // `measureWidget` 统一加回，这里加一次就重复了。
    std::optional<Size> measured;
    if (!children().empty()) {
        measured = ContentControl::measure(availableSize);
    }
    return visual_->measure(view(), contentConstraint(availableSize), measured);
}

void Card::paint(PaintContext& context) { visual_->paint(context, view()); }

void Card::collectProperties(std::vector<PropertyEntry>& properties) const {
    ContentControl::collectProperties(properties);
    addProperty(properties, VariantProperty, variant_);
}

} // namespace jewel
