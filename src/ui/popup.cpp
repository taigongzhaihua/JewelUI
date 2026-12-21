#include <jewel/ui/popup.hpp>

#include <jewel/ui/window.hpp>

#include <algorithm>
#include <utility>
#include "ui/widget_internal.hpp"

namespace jewel {

namespace {

// 浮层窗口的最小尺寸：窗口尺寸为零时平台会拒绝建表面，而"缩到 0"通常是内容暂时为空。
constexpr float kMinExtent = 1.0f;

// 浮层与工作区边缘之间留的余量：内容没有自己的宽度上限时，折行就发生在这里——贴边
// 折行看着比"比屏幕还宽、被裁掉"好，而 PC 上的提示条本来就只在靠近屏幕边缘时才换行。
constexpr float kWorkAreaMargin = 16.0f;

} // namespace

Rect placePopup(Rect anchor,
                Size extent,
                Rect workArea,
                PopupPlacement placement,
                float gap) {
    const float farthestX = workArea.x + (std::max)(workArea.width - extent.width, 0.0f);
    const float farthestY = workArea.y + (std::max)(workArea.height - extent.height, 0.0f);
    const float right = workArea.x + workArea.width;
    const float bottom = workArea.y + workArea.height;

    float x = anchor.x;
    float y = anchor.y;
    switch (placement) {
    case PopupPlacement::Below: {
        y = anchor.y + anchor.height + gap;
        // 下方放不下就翻到上方；上方也放不下就留在下方，交给最后的夹紧。
        if (y + extent.height > bottom) {
            const float above = anchor.y - gap - extent.height;
            if (above >= workArea.y) {
                y = above;
            }
        }
        break;
    }
    case PopupPlacement::Above: {
        y = anchor.y - gap - extent.height;
        if (y < workArea.y) {
            const float below = anchor.y + anchor.height + gap;
            if (below + extent.height <= bottom) {
                y = below;
            }
        }
        break;
    }
    case PopupPlacement::Right: {
        x = anchor.x + anchor.width + gap;
        if (x + extent.width > right) {
            const float left = anchor.x - gap - extent.width;
            if (left >= workArea.x) {
                x = left;
            }
        }
        break;
    }
    case PopupPlacement::Left: {
        x = anchor.x - gap - extent.width;
        if (x < workArea.x) {
            const float rightSide = anchor.x + anchor.width + gap;
            if (rightSide + extent.width <= right) {
                x = rightSide;
            }
        }
        break;
    }
    }
    // 兜底：无论上面怎么翻，结果都不许跑到工作区外面。比工作区还大时只夹左上角。
    x = std::clamp(x, workArea.x, (std::max)(workArea.x, farthestX));
    y = std::clamp(y, workArea.y, (std::max)(workArea.y, farthestY));
    return Rect{x, y, extent.width, extent.height};
}

Rect placePopupWindow(Rect anchor,
                      Size windowExtent,
                      Thickness inset,
                      Rect workArea,
                      PopupPlacement placement,
                      float gap) {
    // 方向和夹紧都按可见本体算：屏幕边缘挡住的应该是看得见的那一块，而不是阴影留白。
    const Rect body = placePopup(anchor, inset.shrink(windowExtent), workArea, placement, gap);
    return Rect{body.x - inset.left, body.y - inset.top, windowExtent.width, windowExtent.height};
}

Popup::Popup(Window& owner) : DispatcherObject(owner.dispatcher()), owner_(&owner) {}

Popup::~Popup() = default;

Popup& Popup::content(Element value) {
    content_ = std::move(value);
    view_.reset();
    if (window_ != nullptr && !window_->isClosed()) {
        window_->content(content_);
    }
    return *this;
}

Popup& Popup::content(Ref<Widget> view) {
    content_ = Element{};
    view_ = std::move(view);
    if (window_ != nullptr && !window_->isClosed()) {
        window_->content(view_);
    }
    return *this;
}

Popup& Popup::placement(PopupPlacement value) {
    placement_ = value;
    return *this;
}

Popup& Popup::gap(float value) {
    gap_ = value;
    return *this;
}

Popup& Popup::ignoresPointer() {
    ignoresPointer_ = true;
    if (window_ != nullptr && !window_->isClosed()) {
        // 已经建好了就在下一次打开时生效——样式位只在创建窗口时给。
        window_ = nullptr;
    }
    return *this;
}

Popup& Popup::transparent() {
    transparent_ = true;
    if (window_ != nullptr && !window_->isClosed()) {
        // 样式位（`WS_EX_LAYERED` 与有无 frame）只在创建窗口时给，因此下次打开重建。
        window_ = nullptr;
    }
    return *this;
}

Popup& Popup::activates() {
    activates_ = true;
    if (window_ != nullptr && !window_->isClosed()) {
        // 激活与否是窗口样式（`WS_EX_NOACTIVATE`）与首次显示的标志，同样只在创建时给。
        window_ = nullptr;
    }
    return *this;
}

Popup& Popup::constrainToOwner(bool value) {
    constrainToOwner_ = value;
    return *this;
}

void Popup::showAt(Rect anchor) {
    if (owner_ == nullptr || owner_->isClosed()) {
        return;
    }
    if (window_ == nullptr || window_->isClosed()) {
        WindowOptions options;
        options.title = "JewelUI 浮层";
        options.mode = WindowMode::Popup;
        options.owner = owner_;
        // 浮层默认不抢激活：提示条一抢焦点，下面控件的悬停就断了；挂在控件上的菜单也不
        // 抢，键盘由宿主窗口转交。自己管键盘的浮层（独立弹出的菜单）用 `activates()`
        // 明确要求，它同时意味着"失焦就消失"。
        options.activatesOnShow = activates_;
        options.dismissOnEscape = true;
        options.resizable = false;
        options.centered = false;
        options.sizeToContent = true;
        // 逐像素透明：剪影（圆角）与阴影都由内容自己画，系统不再插手。
        options.transparent = transparent_;
        options.ignoresPointer = ignoresPointer_;
        // 宽度上限按落点工作区算，而不是给所有浮层写死一个数：内容自己声明的上限（如
        // 移动端的窄提示条）在窗口侧还会再夹一次，这里只是"别比屏幕还宽"的兜底。
        // 要求留在归属窗口内时再按窗口宽度收紧，长提示条会在窗口内折行。
        const Rect work = owner_->workArea();
        float maxWidth = (std::max)(work.width - 2.0f * kWorkAreaMargin, kMinExtent);
        if (constrainToOwner_ && owner_->width() > 0.0f) {
            maxWidth = (std::min)(maxWidth, owner_->width());
        }
        options.maxWidth = (std::max)(maxWidth, kMinExtent);
        options.minWidth = kMinExtent;
        options.minHeight = kMinExtent;
        window_ = Ref<Window>(new Window(options, dispatcher()));
        if (view_ != nullptr) {
            window_->content(view_);
        } else {
            window_->content(content_);
        }
    }
    // 先准备（挂内容、按内容定尺寸、铺好第一帧），再算位置，最后显示：顺序反过来就会
    // 看见浮层先按默认尺寸出现在 (0,0)，下一帧才跳到位。
    window_->prepare();
    // 内容可能为自己画的阴影留了一圈空白（`Widget::visualInset()`），窗口因此比看得见的
    // 本体大。摆放按可见本体算，再把落点收回来，否则提示条会离锚点整整多出一圈留白。
    const Thickness inset = contentInset();
    const Size windowExtent{window_->width(), window_->height()};
    // 锚点给的是归属窗口的客户区坐标；`position()` 是客户区左上角的屏幕位置。
    const Point origin = owner_->position();
    const Rect anchorScreen{
        origin.x + anchor.x, origin.y + anchor.y, anchor.width, anchor.height};
    Rect placementArea = owner_->workArea();
    if (constrainToOwner_ && owner_->width() > 0.0f && owner_->height() > 0.0f) {
        placementArea = Rect{origin.x, origin.y, owner_->width(), owner_->height()};
    }
    const Rect target = placePopupWindow(anchorScreen, windowExtent, inset, placementArea,
                                        placement_, gap_);
    window_->position(Point{target.x, target.y});
    window_->show();
}

void Popup::showAt(const Widget& anchor) { showAt(anchor.boundsInRoot()); }

Thickness Popup::contentInset() const {
    if (window_ == nullptr || window_->isClosed()) {
        return {};
    }
    const Widget* content = detail::contentRoot(*window_);
    return content != nullptr ? content->visualInset() : Thickness{};
}

void Popup::hide() {
    if (window_ != nullptr && !window_->isClosed()) {
        window_->hide();
    }
}

bool Popup::isOpen() const noexcept {
    return window_ != nullptr && !window_->isClosed() && window_->isVisible();
}

Window* Popup::window() const noexcept {
    return window_.get();
}

} // namespace jewel
