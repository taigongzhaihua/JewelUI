#pragma once

// The gallery page, declared once and shared by the sample application and the golden
// render test (design 05 §2.2, §7). Everything here is an Element tree: no widget is
// constructed and nothing is added imperatively — state lives in State, the tree binds
// to it, and commands describe what "the user acted on this" means.

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/check_box.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/controls/range_slider.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/progress_ring.hpp>
#include <jewel/ui/controls/segmented_button.hpp>
#include <jewel/ui/controls/split_button.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/combo_box.hpp>
#include <jewel/ui/controls/divider.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/image.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/menu.hpp>
#include <jewel/ui/controls/number_box.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/tab_control.hpp>
#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace gallery {

inline jewel::Color color(std::uint32_t argb) {
    return jewel::Color::fromArgb(argb);
}

inline std::string numberText(double value) {
    std::ostringstream out;
    out << value;
    return out.str();
}

/// State the page binds to and the commands it raises. The host owns it; the tree only
/// reads and writes through bindings, so a rebuild never loses the values.
struct State {
    /// @brief 造一份带三条初始记录的页面状态。
    ///
    /// 重复器的数据源是一个可观察集合，因此它只能就地构造、不能复制；种子数据放在这里，
    /// 画廊与黄金用例看到的行数也就一致。
    State() {
        notes.add("第一条记录");
        notes.add("第二条记录");
        notes.add("第三条记录");
        for (int index = 0; index < 5000; ++index) {
            log.add(index);
        }
    }

    int clicks = 0;
    jewel::Property<std::string> typed{std::string("可编辑文本")};
    jewel::Property<bool> on{true};
    // 附在按钮上的菜单：同一个 `Ref` 随每次重建被交给新元素，因此菜单的选中态与回调
    // 一直是同一份（声明式重建不会把它变成第二个菜单）。
    jewel::Ref<jewel::Menu> viewMenu;
    // "视图"这一行的下一级菜单：子菜单就是另一个 `Menu`，展开时是浮层里的浮层。
    jewel::Ref<jewel::Menu> viewSubmenu;
    jewel::Property<jewel::CheckBox::CheckState> notify{
        jewel::CheckBox::CheckState::Unchecked};
    jewel::Property<jewel::CheckBox::CheckState> triState{
        jewel::CheckBox::CheckState::Indeterminate};
    /// 单选组当前选中的那一项（组名留空，因此组就是那个 Row）。
    std::string density{std::string("标准")};
    /// 滑杆的值：双向绑定写回来，命令只负责刷新右侧标签。
    jewel::Property<float> volume{42.0f};
    /// 范围滑杆的两个值：同样走双向绑定，命令只负责刷新右侧标签。
    jewel::Property<float> rangeLow{25.0f};
    jewel::Property<float> rangeHigh{75.0f};
    /// 数字输入框的值：双向绑定写回，命令只负责刷新右侧标签。
    jewel::Property<double> count{3.0};
    /// 标签控件当前选中的下标：双向绑定写回，命令负责刷新下方标签。
    jewel::Property<int> tabIndex{0};
    /// 切换按钮的勾选状态：双向绑定，点一下就写回模型。
    jewel::Property<bool> favorite{false};
    /// 重复器的数据：行就是这些字符串，集合自己通知结构变更。
    jewel::ObservableCollection<std::string> notes;
    /// 虚拟化列表的数据：5000 条记录，只实例化可视范围内的那些行。
    jewel::ObservableCollection<int> log;
    /// 新记录的自增序号：保证行文本（也就是行的 key）唯一。
    int nextNote = 4;
    /// 列表项里当前选中的那一行：选中是页面的状态，控件自己不会点一下就选中。
    int selectedRow = 0;
    /// 视图菜单的状态：布局（子菜单里单选的 `viewMode`）与两个开关。菜单每一行的勾选
    /// 标记都从这来——点一下菜单，页面与菜单的标记同时变。
    std::string viewMode{std::string("列表")};
    bool compact = false;
    bool showSidebar = false;
    bool showRuler = true;
    /// 菜单最近一次动作的名字：页面把它显示出来，让"菜单真的操作了页面"一眼可见。
    std::string menuAction{std::string("无")};
    /// 下拉选择框选中的下标：双向绑定写回，右侧标签据此说明选中的是哪一项。
    jewel::Property<int> comboIndex{-1};
    std::function<void()> onClick;
    std::function<void()> onToggle;
    std::function<void()> onDensity;
    std::function<void()> onVolume;
    std::function<void()> onRange;
    std::function<void()> onCount;
    std::function<void()> onTab;
    std::function<void()> onSelect;
    std::function<void()> onMenuAction;
    std::function<void()> onComboPick;
    /// 对话框演示：页面里的按钮只负责提出"打开一个对话框"，具体怎么开归应用外壳。
    std::function<void()> onOpenDialog;
};

/// 下拉选择框演示的选项，按从上到下排列。
inline std::vector<std::string> comboOptions() {
    return {"列表", "网格", "紧凑"};
}

/// 下拉选择框选中项的文字：没有选中时是"未选择"，与占位文本呼应。
inline std::string comboLabel(int index) {
    const std::vector<std::string> options = comboOptions();
    if (index < 0 || index >= static_cast<int>(options.size())) {
        return "未选择";
    }
    return options[static_cast<std::size_t>(index)];
}

/// Text at one type scale, left aligned so a Column does not stretch it.
inline jewel::Element text(std::string value, jewel::style::TypeScale scale) {
    return jewel::Element(jewel::TextBlock(std::move(value)))
        .withProperty(jewel::TextBlock::TypeScaleKey, scale)
        .withProperty(jewel::Widget::HorizontalAlignmentKey, jewel::HorizontalAlignment::Left);
}

/// 标签页演示用页面：纯内容容器（背景、内边距、标题与一段说明）。
inline jewel::Element demoPage(std::string title, std::string body) {
    jewel::Page page;
    page.title(std::move(title));
    page.padding(jewel::Thickness::all(16.0f));
    page.children({text(std::move(body), jewel::style::TypeScale::BodyMedium)});
    return jewel::Element(page);
}

/// 标签页演示用标签项：标签头 + 携带的页面。
inline jewel::Element demoTab(std::string header, jewel::Element page) {
    jewel::TabItem item;
    item.header(std::move(header));
    item.page(std::move(page));
    return jewel::Element(item);
}

/// One option of the density group: the value that matches `label` is the checked one, and
/// picking an option writes the value and asks the host to rebuild so the label follows.
inline jewel::Element radioOption(State& state, std::string label) {
    const bool selected = state.density == label;
    return jewel::Element(jewel::RadioButton(label))
        .withProperty(jewel::RadioButton::IsCheckedKey, selected)
        .withCommand(jewel::Command([&state, label] {
            state.density = label;
            if (state.onDensity) {
                state.onDensity();
            }
        }));
}

/// 64x64 双色棋盘位图：演示图像画刷的采样、拉伸、平铺与九宫格。
///
/// 位图按身份缓存，因此整个页面共用同一份像素即可，后端只上传一次。
inline jewel::Bitmap checkerBitmap() {
    constexpr int kSide = 64;
    constexpr int kCell = 8;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kSide) * kSide * 4u, 0);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const bool light = ((x / kCell) + (y / kCell)) % 2 == 0;
            const std::size_t index = (static_cast<std::size_t>(y) * kSide + x) * 4u;
            pixels[index + 0] = light ? 0xFF : 0x67;
            pixels[index + 1] = light ? 0xFF : 0x50;
            pixels[index + 2] = light ? 0xFF : 0xA4;
            pixels[index + 3] = 0xFF;
        }
    }
    return jewel::Bitmap::fromPixels(
        jewel::Size{static_cast<float>(kSide), static_cast<float>(kSide)}, pixels);
}

/// 图标按钮用的 24×24 加号：`currentColor` 让控件按样式名改写图标颜色。对称路径也让
/// 黄金帧里"图标墨迹居中"可以直接按包围盒中心来量。
inline jewel::SvgDocument iconDocument() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M11 5h2v6h6v2h-6v6h-2v-6H5v-2h6z" fill="currentColor"/></svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}

/// 菜单行首的两个演示图标。行首槽里的图形是 SVG 路径，`currentColor` 由设计包按行的
/// 文字色解析，因此它们会跟着主题与禁用态一起变色——不是位图资源，也不进图集。
inline jewel::SvgDocument listIcon() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M4 6h16v2H4zm0 5h16v2H4zm0 5h16v2H4z" fill="currentColor"/></svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}

inline jewel::SvgDocument infoIcon() {
    const jewel::Result<jewel::SvgDocument> parsed = jewel::SvgDocument::parse(
        R"svg(<svg viewBox="0 0 24 24"><path d="M12 2a10 10 0 100 20 10 10 0 000-20zm1 15h-2v-6h2zm0-8h-2V7h2z" fill="currentColor"/></svg>)svg");
    return parsed.hasValue() ? parsed.value() : jewel::SvgDocument{};
}

inline jewel::Ref<jewel::MenuItem> menuHeading(std::string label) {
    jewel::Ref<jewel::MenuItem> item(new jewel::MenuItem(std::move(label)));
    item->kind(jewel::MenuItemKind::Heading);
    return item;
}

/// 视图菜单里的一项布局（子菜单里的单选）：勾选的正是当前模式，选中就把模式写进去、
/// 把“最近一次菜单动作”记下来，再请宿主重建——菜单的勾选标记与页面上的状态行都跟着变。
inline jewel::Ref<jewel::MenuItem> viewModeEntry(State& state, std::string label) {
    jewel::Ref<jewel::MenuItem> item(new jewel::MenuItem(label));
    item->mark(state.viewMode == label ? jewel::MenuMark::Radio : jewel::MenuMark::None);
    item->command(jewel::Command([&state, label] {
        state.viewMode = label;
        state.menuAction = label;
        if (state.onMenuAction) {
            state.onMenuAction();
        }
    }));
    return item;
}

/// 视图菜单里的一项开关：勾选就是当前值，点一下取反。
inline jewel::Ref<jewel::MenuItem> switchEntry(State& state, std::string label, bool& value) {
    jewel::Ref<jewel::MenuItem> item(new jewel::MenuItem(label));
    item->mark(value ? jewel::MenuMark::Check : jewel::MenuMark::None);
    item->command(jewel::Command([&state, &value, label] {
        value = !value;
        state.menuAction = label;
        if (state.onMenuAction) {
            state.onMenuAction();
        }
    }));
    return item;
}

/// “布局”子菜单的行：列表/网格是单选的一对，紧凑是开关。
inline std::vector<jewel::Ref<jewel::MenuItem>> viewSubmenuEntries(State& state) {
    return {
        viewModeEntry(state, "列表"),
        viewModeEntry(state, "网格"),
        switchEntry(state, "紧凑", state.compact),
    };
}

/// 按钮上那份视图菜单的行：勾选标记跟着 `State` 走，每一行选中之后做什么写在自己的
/// `command()` 上——菜单不是纯外观，选一项就真的改一次状态。
inline std::vector<jewel::Ref<jewel::MenuItem>> viewMenuEntries(State& state) {
    jewel::Ref<jewel::MenuItem> layout(new jewel::MenuItem("布局"));
    layout->shortcut("Alt+V");
    layout->icon(listIcon());
    layout->submenu(jewel::Ref<jewel::Widget>(state.viewSubmenu));
    jewel::Ref<jewel::MenuItem> properties(new jewel::MenuItem("属性"));
    properties->shortcut("Alt+Enter");
    properties->icon(infoIcon());
    properties->command(jewel::Command([&state] {
        state.menuAction = "属性";
        if (state.onMenuAction) {
            state.onMenuAction();
        }
    }));
    return {
        menuHeading("视图"),
        layout,
        menuHeading("其他"),
        switchEntry(state, "显示侧栏", state.showSidebar),
        switchEntry(state, "显示标尺", state.showRuler),
        properties,
    };
}

inline jewel::Element buildPage(State& state) {
    const jewel::Brush accent = jewel::SolidBrush{color(0xFF6750A4)};
    const jewel::Brush tint = jewel::SolidBrush{color(0x336750A4)};
    const jewel::Bitmap checker = checkerBitmap();
    // 平铺按位图的原始尺寸重复，因此棋盘不会被拉伸成渐变。
    jewel::ImageBrush tiled{.image = checker};
    tiled.stretch = jewel::Stretch::None;
    tiled.tile = jewel::TileMode::Tile;

    // 滚动的演示行：定宽，比视口大，两个方向都能滚。
    const auto scrollRow = [&accent, &tint](int index) -> jewel::Element {
        jewel::Border row;
        row.cornerRadius(8.0f);
        row.background(index % 2 == 0 ? tint : accent);
        row.minWidth(560.0f);
        row.padding(jewel::Thickness::all(8.0f));
        row.children({text("第 " + std::to_string(index) + " 行：拖滑块 / 点滑轨 / 滚滚轮",
                           jewel::style::TypeScale::BodyMedium)});
        return jewel::Element(std::move(row));
    };

    // 卡片是纯容器：三种样式只改容器色、轮廓与高度层级，内边距与内容仍由控件和
    // 子元素自己决定（这里是默认的 16 DIP）。
    const auto cardOf = [](const char* style, std::string label) {
        jewel::Card card;
        card.variant(style);
        // 卡片按内容定尺寸——宽度由布局给，所以这里两个文字行之外再钉一个 200 DIP。
        // 只放一行标签时它就只有标签那么大，看起来不像卡片。
        card.content(jewel::Column().spacing(4.0f).children({
            text(std::move(label), jewel::style::TypeScale::TitleMedium),
            text("内容自己定尺寸：内边距 + 文字", jewel::style::TypeScale::BodyMedium),
        }));
        return jewel::Element(std::move(card));
    };

    // 图标按钮：图标是页面自己的 SVG，控件只负责容器、状态层、焦点环，并把
    // `currentColor` 换成当前样式的图标色。四种 MD3 样式各一对（未选中 + 选中），
    // 未选中与选中是不同的令牌，因此并排摆出来就能看出两态的区别。
    const jewel::SvgDocument icon = iconDocument();
    // 带前置图标的列表项：`content()` 就是前置槽，控件负责把它摆进 24 DIP 的槽位，
    // 并把图标染成 `on-surface-variant`（选中时是 `on-secondary-container`）。
    const auto listItemWithIcon = [&icon](std::string title, std::string supporting) {
        jewel::ListItem item(std::move(title));
        item.supportingText(std::move(supporting));
        item.content(jewel::Element(jewel::VectorImage(icon)));
        return jewel::Element(std::move(item));
    };
    const auto iconButtonOf = [&icon](const char* style, bool selected) {
        jewel::IconButton button;
        button.variant(style);
        button.checked(selected);
        button.content(jewel::Element(jewel::VectorImage(icon)));
        return jewel::Element(std::move(button));
    };

    // 整页装进滚动视口：内容比窗口高时用滚轮、滚动条继续往下看，而不是被裁掉。
    // 视口自己不带内边距，24 DIP 的留白还留在内容那一层，滚动时贴着边缘的只有它。
    jewel::Column page;
    page.spacing(16.0f)
        .padding(jewel::Thickness::all(24.0f))
        .children({
            text("JewelUI 控件", jewel::style::TypeScale::HeadlineMedium)
                .withProperty(jewel::Widget::TooltipKey,
                              std::string("工具提示：容器、圆角与阴影都由设计包画，"
                                          "它是一块逐像素透明的浮层窗口")),
            text("整页是一棵 Element 树：布局、状态与文案都在声明里",
                 jewel::style::TypeScale::BodyMedium),

            // 滚动视口：正文容器夹在两根滚动条中间。滑块可拖动、滑轨空白处可翻页，
            // 滚轮与键盘直接改偏移；两条条同时出现是因为内容两个方向都溢出。
            jewel::ScrollViewer()
                .content(jewel::Column().spacing(8.0f).children({
                    scrollRow(1),
                    scrollRow(2),
                    scrollRow(3),
                    scrollRow(4),
                    scrollRow(5),
                    scrollRow(6),
                    scrollRow(7),
                    scrollRow(8),
                }))
                .minWidth(380.0f)
                .maxWidth(380.0f)
                .minHeight(200.0f)
                .maxHeight(200.0f)
                .horizontalAlignment(jewel::HorizontalAlignment::Left)
                .verticalAlignment(jewel::VerticalAlignment::Top),

            // A command is the declarative form of "when the user acts on this".
            // MD3 的五个常用按钮变体在这里各出现一次：容器、标签、轮廓与高度层级
            // 全部由变体决定，代码里没有颜色字面量。
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::Button("确定"))
                    .withCommand(jewel::Command([&state] {
                        if (state.onClick) {
                            state.onClick();
                        }
                    })),
                jewel::Element(jewel::Button("色调"))
                    .withProperty(jewel::Button::VariantKey,
                                  std::string("tonal")),
                jewel::Element(jewel::Button("轮廓"))
                    .withProperty(jewel::Button::VariantKey,
                                  std::string("outlined")),
                jewel::Element(jewel::Button("文字"))
                    .withProperty(jewel::Button::VariantKey,
                                  std::string("text")),
                jewel::Element(jewel::Button("抬升"))
                    .withProperty(jewel::Button::VariantKey,
                                  std::string("elevated")),
                jewel::Element(jewel::Button("菜单"))
                    .withProperty(jewel::Widget::FlyoutKey,
                                  jewel::Ref<jewel::Widget>(state.viewMenu))
                    .withProperty(jewel::Widget::ContextMenuKey,
                                  jewel::Ref<jewel::Widget>(state.viewMenu)),
                jewel::Element(jewel::Button("不可用"))
                    .withProperty(jewel::Control::EnabledKey, false),
            }),
            // 分裂按钮：主段执行主动作（与按钮同一个命令出口），箭头段展开浮层菜单。
            // 两段共用同一套按钮令牌，中间留一条 2 DIP 缝；禁用的那一只整只变淡。
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::SplitButton("保存"))
                    .withProperty(jewel::Widget::FlyoutKey,
                                  jewel::Ref<jewel::Widget>(state.viewMenu))
                    .withCommand(jewel::Command([&state] {
                        if (state.onClick) {
                            state.onClick();
                        }
                    })),
                jewel::Element(jewel::SplitButton("色调"))
                    .withProperty(jewel::SplitButton::VariantKey, std::string("tonal"))
                    .withProperty(jewel::Widget::FlyoutKey,
                                  jewel::Ref<jewel::Widget>(state.viewMenu)),
                jewel::Element(jewel::SplitButton("描边"))
                    .withProperty(jewel::SplitButton::VariantKey, std::string("outlined"))
                    .withProperty(jewel::Widget::FlyoutKey,
                                  jewel::Ref<jewel::Widget>(state.viewMenu)),
                jewel::Element(jewel::SplitButton("不可用"))
                    .withProperty(jewel::Control::EnabledKey, false),
            }),
            text("已点击 " + std::to_string(state.clicks) + " 次",
                 jewel::style::TypeScale::BodySmall),
            // 视图菜单真的在操作页面：勾选/单选写进状态，这一行跟着状态走，菜单里选了
            // 什么一眼就能看到。
            text("视图：" + state.viewMode + (state.compact ? "（紧凑）" : "") + " · 侧栏 " +
                     (state.showSidebar ? "开" : "关") + " · 标尺 " +
                     (state.showRuler ? "开" : "关") + " · 菜单操作：" + state.menuAction,
                 jewel::style::TypeScale::BodySmall),

            // 切换按钮：未选与已选并排，两种状态一眼可比。选中只换容器、轮廓与标签色，
            // 尺寸、内边距与按钮完全一致；勾选走属性键，点一下就把值写回模型。
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::ToggleButton("收藏"))
                    .withBinding(jewel::ToggleButton::IsCheckedKey,
                                 jewel::bindTwoWay(state.favorite)),
                jewel::Element(jewel::ToggleButton("已选"))
                    .withProperty(jewel::ToggleButton::IsCheckedKey, true),
            }),

            // 芯片：默认的 assist 只触发动作，filter 带选中态。选中只换容器与标签色，
            // 并在标签前画一个包自己画的 16 DIP 对勾——没有图标系统，也没有资源。
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::Chip("辅助芯片"))
                    .withProperty(jewel::Widget::TooltipKey,
                                  std::string("工具提示：指针停在这里 0.6 秒就弹出来，"
                                              "它是一块浮层窗口，移开就收起")),
                jewel::Element(jewel::Chip("筛选"))
                    .withProperty(jewel::Chip::VariantKey, std::string("filter"))
                    .withProperty(jewel::Chip::IsCheckedKey, false)
                    .withProperty(jewel::Widget::TooltipKey, std::string("筛选：可选中")),
                jewel::Element(jewel::Chip("已筛选"))
                    .withProperty(jewel::Chip::VariantKey, std::string("filter"))
                    .withProperty(jewel::Chip::IsCheckedKey, true)
                    .withProperty(jewel::Widget::TooltipKey,
                                  std::string("提示条贴着控件下沿；下面放不下时会翻到上面")),
            }),

            // 图标按钮：四种样式各摆一个，standard / filled / tonal 再各加一个选中的——
            // 选中与未选中是两套容器色，点一下就看得到变化。容器、轮廓、图标色全来自
            // 样式名，尺寸恒为 40 DIP 见方。
            jewel::Row().spacing(12.0f).children({
                iconButtonOf("standard", false),
                iconButtonOf("standard", true),
                iconButtonOf("filled", false),
                iconButtonOf("filled", true),
                iconButtonOf("tonal", false),
                iconButtonOf("tonal", true),
                iconButtonOf("outlined", false),
            }),

            // 分段按钮：一个控件拥有三段、恰好一段选中。段宽随标签走，两端是圆的、内部
            // 共享边是直角的 1 DIP `outline`；选中段换容器色并在标签前多画一个对勾。
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::SegmentedButton())
                    .withProperty(jewel::SegmentedButton::ItemsKey,
                                  std::vector<std::string>{"日", "周", "月"})
                    .withProperty(jewel::SegmentedButton::IsSelectedIndexKey, 1),
                text("分段按钮：一个控件一个选中", jewel::style::TypeScale::BodyMedium),
            }),

            // 分隔线：通栏与缩进两种横线各画一条，再加一根夹在两段文字之间的竖线。
            // 横线只占 1 DIP 高、长度靠对齐撑满，所以它自己不需要写宽度；竖线反过来，
            // 高度由同一行里最高的那段文字撑出来。
            jewel::Column().spacing(8.0f).children({
                text("分隔线：通栏（贯穿父控件）/ 缩进到内容区 / 竖线",
                     jewel::style::TypeScale::BodyMedium),
                jewel::Element(jewel::Divider()),
                jewel::Element(jewel::Divider())
                    .withProperty(jewel::Divider::VariantKey, std::string("inset")),
                jewel::Row().spacing(12.0f).children({
                    text("左栏", jewel::style::TypeScale::BodyMedium),
                    jewel::Element(jewel::Divider())
                        .withProperty(jewel::Divider::VerticalKey, true),
                    text("竖线把两段文字分开", jewel::style::TypeScale::BodyMedium),
                }),
            }),

            // 重复器：行来自一个 `ObservableCollection`，行怎么画由工厂决定。两个按钮
            // 只改集合——重复器自己重建行，页面其余部分（包括这行按钮）一动不动，
            // 这正是声明式列表想要的粒度。
            jewel::Column().spacing(8.0f).children({
                jewel::Row().spacing(8.0f).children({
                    jewel::Element(jewel::Button("加一行"))
                        .withProperty(jewel::Button::VariantKey,
                                      std::string("tonal"))
                        .withCommand(jewel::Command([&state] {
                            state.notes.add("第 " + std::to_string(state.nextNote++) + " 条记录");
                        })),
                    jewel::Element(jewel::Button("去掉一行"))
                        .withProperty(jewel::Button::VariantKey,
                                      std::string("text"))
                        .withCommand(jewel::Command([&state] {
                            if (state.notes.size() > 0) {
                                state.notes.removeAt(state.notes.size() - 1);
                            }
                        })),
                    text("重复器：行的数据在集合里", jewel::style::TypeScale::BodyMedium),
                }),
                jewel::Element(
                    jewel::Repeat()
                        .source(jewel::itemsSource(
                            state.notes, [](const std::string& note, std::size_t) {
                                return jewel::Element(jewel::TextBlock(note))
                                    .withKey(note)
                                    .withProperty(jewel::TextBlock::TypeScaleKey,
                                                  jewel::style::TypeScale::BodyMedium)
                                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                                  jewel::HorizontalAlignment::Left);
                            }))
                        .spacing(4.0f)),
            }),

            // 列表：`List` = `Repeat` + 选中。行怎么摆、要不要虚拟化全归 `itemsLayout`，
            // `List` 只管选中、行激活与方向键漫游。选中由控件自己保存，页面用
            // `selectedIndex` 读、用 `onActivated` 观察"用户点了哪一行"。
            jewel::List()
                .source(jewel::rowsSource({
                    jewel::Element(jewel::ListItem("收件箱").trailingText("24"))
                        .withKey("inbox"),
                    jewel::Element(jewel::ListItem("已加星标").supportingText("共 3 项"))
                        .withKey("starred"),
                    jewel::Element(jewel::ListItem("离线相册")
                                       .supportingText("点一下选中这一行")
                                       .content(jewel::Element(jewel::VectorImage(icon))))
                        .withKey("album"),
                }))
                .selectedIndex(state.selectedRow)
                .onActivated([&state](std::size_t index) {
                    state.selectedRow = static_cast<int>(index);
                    if (state.onSelect) {
                        state.onSelect();
                    }
                }),

            // 虚拟化：同一套控件，只因为设了行距（`itemExtent`）又挂在滚动视口里，
            // `itemsLayout` 的默认值 `Auto` 就选了虚拟化布局——5000 行只实例化可视范围。
            // 换成 `ItemsLayout::Wrap` 或 `Stack` 就退回全量实例化。
            jewel::Column().spacing(8.0f).children({
                text("虚拟化列表：5000 条记录，只实例化可视范围",
                     jewel::style::TypeScale::BodyMedium),
                jewel::Grid().rows({jewel::GridLength::pixels(240.0f)}).children({
                    jewel::Element(jewel::ScrollViewer().content(jewel::Element(
                        jewel::Repeat()
                            .source(jewel::itemsSource(
                                state.log, [](int value, std::size_t) {
                                    return jewel::Element(jewel::ListItem(
                                                              "记录 " + std::to_string(value))
                                                              .trailingText("虚拟化"))
                                        .withKey(std::to_string(value));
                                }))
                            .itemExtent(56.0f)
                            .overscan(2)))),
                }),
            }),

            // Two-way binding: typing writes typed, the label below reads it.
            jewel::Element(jewel::TextBox())
                .withProperty(jewel::TextBox::PlaceholderKey, std::string("在这里输入…"))
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withBinding(jewel::TextBox::TextKey, jewel::bindTwoWay(state.typed)),

            // 变体只改绘制：同一个控件，描边式（MD3 outlined）与填充式行为完全一致。
            jewel::Element(jewel::TextBox())
                .withProperty(jewel::TextBox::VariantKey,
                              std::string("outlined"))
                .withProperty(jewel::TextBox::PlaceholderKey, std::string("描边变体 Outlined"))
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left),

            // 多行盒子：回车换行、按内容折行，高度不够时纵向滚动。
            jewel::Element(jewel::TextBox())
                .withProperty(jewel::TextBox::PlaceholderKey,
                              std::string("多行输入：回车换行，超出高度滚动"))
                .withProperty(jewel::TextBox::AcceptsReturnKey, true)
                .withProperty(jewel::TextBox::WrappingKey, jewel::TextWrapping::Wrap)
                .withProperty(jewel::Widget::MaxHeightKey, 96.0f)
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left),
            jewel::Element(jewel::TextBlock())
                .withProperty(jewel::TextBlock::TypeScaleKey, jewel::style::TypeScale::BodyLarge)
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withBinding(jewel::TextBlock::TextKey, jewel::bind(state.typed)),

            // 下拉选择框：展开的是一份菜单浮层（不抢激活、键盘由窗口转交），当前选中项带
            // 单选标记。右侧标签读双向绑定写回的下标，说明选中的是哪一项。
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::ComboBox())
                    .withProperty(jewel::ComboBox::ItemsKey, comboOptions())
                    .withProperty(jewel::ComboBox::PlaceholderKey, std::string("请选择…"))
                    .withProperty(jewel::Widget::MaxWidthKey, 200.0f)
                    .withProperty(jewel::Widget::HorizontalAlignmentKey,
                                  jewel::HorizontalAlignment::Left)
                    .withBinding(jewel::ComboBox::SelectedIndexKey,
                                 jewel::bindTwoWay(state.comboIndex))
                    .withCommand(jewel::Command([&state] {
                        if (state.onComboPick) {
                            state.onComboPick();
                        }
                    })),
                text("下拉选择：" + comboLabel(state.comboIndex.get()),
                     jewel::style::TypeScale::BodyMedium),
            }),

            // 对话框：窗口内的模态遮罩 + 居中卡片（`Window::showDialog()`）。打开与结果
            // 归应用外壳：按钮只说"用户想开一个对话框"。
            jewel::Element(jewel::Button("打开对话框"))
                .withProperty(jewel::Button::VariantKey, std::string("tonal"))
                .withProperty(jewel::Widget::HorizontalAlignmentKey,
                              jewel::HorizontalAlignment::Left)
                .withCommand(jewel::Command([&state] {
                    if (state.onOpenDialog) {
                        state.onOpenDialog();
                    }
                })),

            // Toggle state lives in "on"; the command rebuilds so the label follows.
            jewel::Row().spacing(12.0f).children({
                jewel::Element(jewel::ToggleSwitch())
                    .withBinding(jewel::ToggleSwitch::CheckedKey, jewel::bindTwoWay(state.on))
                    .withCommand(jewel::Command([&state] {
                        if (state.onToggle) {
                            state.onToggle();
                        }
                    })),
                text(state.on.get() ? "开关：开" : "开关：关", jewel::style::TypeScale::BodyMedium),
            }),

            // 复选框：两态与三态并排各一个，标签跟着状态变（命令重建整页）。
            jewel::Row().spacing(16.0f).children({
                jewel::Element(jewel::CheckBox("接收通知"))
                    .withBinding(jewel::CheckBox::CheckStateKey,
                                 jewel::bindTwoWay(state.notify)),
                jewel::Element(jewel::CheckBox("三态（不确定）"))
                    .withBinding(jewel::CheckBox::CheckStateKey,
                                 jewel::bindTwoWay(state.triState))
                    .withProperty(jewel::CheckBox::IsThreeStateKey, true),
                text(state.notify.get() == jewel::CheckBox::CheckState::Checked ? "已订阅" : "未订阅",
                     jewel::style::TypeScale::BodyMedium),
            }),

            // 单选按钮：组名留空，因此这一行就是一组——点一个，其它自动让位；右侧标签说明
            // 选中值，命令重建整页来刷新它。
            jewel::Row().spacing(16.0f).children({
                radioOption(state, std::string("紧凑")),
                radioOption(state, std::string("标准")),
                radioOption(state, std::string("宽松")),
                text("密度：" + state.density, jewel::style::TypeScale::BodyMedium),
            }),

            // 进度条与圆环：确定态跟着取值走，不定态由设计包自己循环，控件只说明
            // "没有具体进度"。圆环按正方形占位，因此和进度条分两行摆。
            jewel::Column().spacing(12.0f).children({
                jewel::Element(jewel::ProgressBar())
                    .withProperty(jewel::ProgressBar::ValueKey, 35.0f),
                jewel::Element(jewel::ProgressBar())
                    .withProperty(jewel::ProgressBar::IsIndeterminateKey, true),
            }),
            jewel::Row().spacing(16.0f).children({
                jewel::Element(jewel::ProgressRing())
                    .withProperty(jewel::ProgressRing::ValueKey, 70.0f),
                jewel::Element(jewel::ProgressRing())
                    .withProperty(jewel::ProgressRing::IsIndeterminateKey, true),
                text("圆环：确定态 / 不定态", jewel::style::TypeScale::BodyMedium),
            }),

            // 三种卡片样式并排：容器色、轮廓与高度层级都由样式名决定。
            jewel::Row().spacing(12.0f).children({
                cardOf("filled", "填充卡片"),
                cardOf("elevated", "抬升卡片"),
                cardOf("outlined", "描边卡片"),
            }),

            // 滑杆：拖拇指、点轨道、方向键都能改值；值走双向绑定，右侧标签靠命令重建刷新。
            jewel::Row().spacing(16.0f).children({
                jewel::Element(jewel::Slider())
                    .withProperty(jewel::Widget::MinWidthKey, 240.0f)
                    .withProperty(jewel::Widget::MaxWidthKey, 240.0f)
                    .withBinding(jewel::Slider::ValueKey, jewel::bindTwoWay(state.volume))
                    .withCommand(jewel::Command([&state] {
                        if (state.onVolume) {
                            state.onVolume();
                        }
                    })),
                text("音量：" + std::to_string(static_cast<int>(state.volume.get())),
                     jewel::style::TypeScale::BodyMedium),
            }),

            // 范围滑杆：两个拇指夹出一段区间。两拇指之间是主色，焦点环跟着活动拇指；
            // 指针拖动离得近的拇指，Tab 在两只拇指之间漫游，方向键只动活动拇指。
            jewel::Row().spacing(16.0f).children({
                jewel::Element(jewel::RangeSlider())
                    .withProperty(jewel::Widget::MinWidthKey, 240.0f)
                    .withProperty(jewel::Widget::MaxWidthKey, 240.0f)
                    .withBinding(jewel::RangeSlider::LowKey, jewel::bindTwoWay(state.rangeLow))
                    .withBinding(jewel::RangeSlider::HighKey,
                                 jewel::bindTwoWay(state.rangeHigh))
                    .withCommand(jewel::Command([&state] {
                        if (state.onRange) {
                            state.onRange();
                        }
                    })),
                text("区间：" + std::to_string(static_cast<int>(state.rangeLow.get())) + "–" +
                         std::to_string(static_cast<int>(state.rangeHigh.get())),
                     jewel::style::TypeScale::BodyMedium),
            }),

            // 数字输入框：右边一列上下步进按钮。键入只改文本，Enter 或失焦才提交并
            // 夹进范围；上/下按步长走、PageUp/PageDown 按大步走；指针点步进按钮或
            // 键盘步进都会把新值写回双向绑定并刷新右侧标签。
            jewel::Row().spacing(16.0f).children({
                jewel::Element(jewel::NumberBox())
                    .withProperty(jewel::Widget::MinWidthKey, 160.0f)
                    .withProperty(jewel::Widget::MaxWidthKey, 160.0f)
                    .withProperty(jewel::NumberBox::MinimumKey, 0.0)
                    .withProperty(jewel::NumberBox::MaximumKey, 10.0)
                    .withProperty(jewel::NumberBox::StepKey, 1.0)
                    .withBinding(jewel::NumberBox::ValueKey, jewel::bindTwoWay(state.count))
                    .withCommand(jewel::Command([&state] {
                        if (state.onCount) {
                            state.onCount();
                        }
                    })),
                jewel::Element(jewel::NumberBox())
                    .withProperty(jewel::Widget::MinWidthKey, 160.0f)
                    .withProperty(jewel::Widget::MaxWidthKey, 160.0f)
                    .withProperty(jewel::NumberBox::VariantKey, std::string("outlined"))
                    .withProperty(jewel::NumberBox::ValueKey, 2.5)
                    .withProperty(jewel::NumberBox::PlaceholderKey, std::string("数量")),
                text("数量：" + numberText(state.count.get()), jewel::style::TypeScale::BodyMedium),
            }),

            // 标签控件：元素子项是 TabItem 原子控件，每个标签携带一个 Page。点击标签或
            // 方向键切换选中与页面；选中的下标走双向绑定，右侧标签靠命令重建刷新。
            jewel::Element(jewel::TabControl().children({
                demoTab("常规", demoPage("常规设置", "这是第一个标签页的 Page 内容。")),
                demoTab("外观", demoPage("外观设置", "这是第二个标签页的 Page 内容。")),
                demoTab("关于", demoPage("关于", "这是第三个标签页的 Page 内容。")),
            }))
                .withProperty(jewel::Widget::MinHeightKey, 160.0f)
                .withBinding(jewel::TabControl::SelectedIndexKey, jewel::bindTwoWay(state.tabIndex))
                .withCommand(jewel::Command([&state] {
                    if (state.onTab) {
                        state.onTab();
                    }
                })),
            text("当前标签：" + std::to_string(state.tabIndex.get()),
                 jewel::style::TypeScale::BodyMedium),

            text("TitleLarge", jewel::style::TypeScale::TitleLarge),
            text("BodyMedium — 行高与字距来自主题", jewel::style::TypeScale::BodyMedium),
            text("LabelSmall 说明文字", jewel::style::TypeScale::LabelSmall),

            // 图像只是一类画刷：同一个 `ImageBrush` 既做 `Image` 控件的源，也能直接
            // 当任意控件的背景画刷，两者走同一条 `drawShape` 通道。
            jewel::Row().spacing(12.0f).children({
                [&checker] {
                    jewel::Image image{checker};
                    image.cornerRadius(12.0f);
                    return jewel::Element(std::move(image));
                }(),
                jewel::Border()
                    .cornerRadius(16.0f)
                    .background(tiled)
                    .elevation(jewel::style::ElevationLevel::Level1)
                    .padding(jewel::Thickness::all(12.0f))
                    .children({text("图像画刷直接做背景：平铺 + 圆角",
                                    jewel::style::TypeScale::BodyMedium)}),
            }),

            // 四角独立 + 连续圆角：半径 4/12/24/12，平滑度 0.6 把圆弧融成超椭圆。
            // 边框四边宽度不同（左边 6 DIP，其余 1 DIP），画刷四边共用。
            jewel::Border()
                .cornerRadius(jewel::CornerRadii{4.0f, 12.0f, 24.0f, 12.0f}, 0.6f)
                .background(tint)
                .elevation(jewel::style::ElevationLevel::Level3)
                .borderBrush(accent)
                .borderThickness(jewel::Thickness{6.0f, 1.0f, 1.0f, 1.0f})
                .padding(jewel::Thickness::all(16.0f))
                .children({text("四角不同圆角 4 / 12 / 24 / 12，左边框 6 DIP，连续圆角 0.6",
                                jewel::style::TypeScale::BodyMedium)}),
        });
    // 只纵向滚动：横向设成 `Disabled` 让内容按视口宽度测量，否则正文会用"内容想要多宽"
    // 去换滚动条（`Auto` 的标准语义），整页就被自己最宽的那一行撑窄。
    jewel::ScrollViewer viewport;
    viewport.horizontalScrollBarVisibility(jewel::ScrollBarVisibility::Disabled).content(page);
    return jewel::Element(std::move(viewport));
}

} // namespace gallery