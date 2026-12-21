#include <jewel/style/control_visual.hpp>

#include <memory>
#include <optional>
#include <string_view>

namespace jewel::style::md3 {
namespace {

// MD3 导航项保持既有 MD3 导航抽屉外观：把导航项快照翻成列表项的 navigation /
// navigation-compact 样式，复用 MD3 列表项视觉里的指示器、图标槽与文字排版。
ListItemView listItemViewOf(const NavigationItemView& view) {
    return ListItemView{
        .theme = view.theme,
        .text = view.text,
        .supportingText = view.supportingText,
        .trailingText = view.trailingText,
        .bounds = view.bounds,
        .dpiScale = view.dpiScale,
        .variant = view.compact ? "navigation-compact" : "navigation",
        .hasLeading = view.hasLeading,
        .leadingSize = view.leadingSize,
        .enabled = view.enabled,
        .hovered = view.hovered,
        .pressed = view.pressed,
        .focused = view.focused,
        .selected = view.selected,
        .showDivider = view.showDivider,
        .customBody = view.customBody,
    };
}

class Md3NavigationItemVisual final : public NavigationItemVisual {
public:
    explicit Md3NavigationItemVisual(VisualHost& host) : list_(createListItemVisual(host)) {}

    Size measure(const NavigationItemView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const NavigationItemView& view) const override;
    void stateChanged(const NavigationItemView& view) override;
    void paint(PaintContext& context, const NavigationItemView& view) override;
    void pressed(const NavigationItemView& view, Point position) override;
    void released(const NavigationItemView& view) override;
    Rect leadingBounds(const NavigationItemView& view) const override;
    Color contentColor(const NavigationItemView& view) const override;

private:
    std::unique_ptr<ListItemVisual> list_;
};

Size Md3NavigationItemVisual::measure(const NavigationItemView& view,
                                      Size available,
                                      std::optional<Size> content) {
    return list_->measure(listItemViewOf(view), available, content);
}

Shape Md3NavigationItemVisual::surface(const NavigationItemView& view) const {
    return list_->surface(listItemViewOf(view));
}

void Md3NavigationItemVisual::stateChanged(const NavigationItemView& view) {
    list_->stateChanged(listItemViewOf(view));
}

void Md3NavigationItemVisual::paint(PaintContext& context, const NavigationItemView& view) {
    list_->paint(context, listItemViewOf(view));
}

void Md3NavigationItemVisual::pressed(const NavigationItemView& view, Point position) {
    list_->pressed(listItemViewOf(view), position);
}

void Md3NavigationItemVisual::released(const NavigationItemView& view) {
    list_->released(listItemViewOf(view));
}

Rect Md3NavigationItemVisual::leadingBounds(const NavigationItemView& view) const {
    return list_->leadingBounds(listItemViewOf(view));
}

Color Md3NavigationItemVisual::contentColor(const NavigationItemView& view) const {
    return list_->contentColor(listItemViewOf(view));
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<NavigationItemVisual> createNavigationItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3NavigationItemVisual>(host);
}

} // namespace jewel::style
