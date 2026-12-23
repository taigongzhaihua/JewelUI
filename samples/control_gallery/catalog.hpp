#pragma once
#include <jewel/style/standard_icons.hpp>
#include <jewel/ui/controls/frame.hpp>

#include <algorithm>
#include <sstream>

#include "pages/badge_page.hpp"
#include "pages/border_page.hpp"
#include "pages/button_page.hpp"
#include "pages/canvas_page.hpp"
#include "pages/card_page.hpp"
#include "pages/check_box_page.hpp"
#include "pages/chip_page.hpp"
#include "pages/column_page.hpp"
#include "pages/combo_box_page.hpp"
#include "pages/dialog_page.hpp"
#include "pages/divider_page.hpp"
#include "pages/dock_page.hpp"
#include "pages/expander_page.hpp"
#include "pages/fab_page.hpp"
#include "pages/frame_page.hpp"
#include "pages/grid_page.hpp"
#include "pages/icon_button_page.hpp"
#include "pages/image_page.hpp"
#include "pages/list_item_page.hpp"
#include "pages/list_page.hpp"
#include "pages/menu_page.hpp"
#include "pages/navigation_view_page.hpp"
#include "pages/number_box_page.hpp"
#include "pages/page_demo.hpp"
#include "pages/progress_bar_page.hpp"
#include "pages/progress_ring_page.hpp"
#include "pages/radio_button_page.hpp"
#include "pages/range_slider_page.hpp"
#include "pages/row_page.hpp"
#include "pages/scroll_viewer_page.hpp"
#include "pages/search_box_page.hpp"
#include "pages/segmented_button_page.hpp"
#include "pages/slider_page.hpp"
#include "pages/snackbar_page.hpp"
#include "pages/split_button_page.hpp"
#include "pages/split_view_page.hpp"
#include "pages/stack_page.hpp"
#include "pages/tab_control_page.hpp"
#include "pages/text_block_page.hpp"
#include "pages/text_box_page.hpp"
#include "pages/title_bar_page.hpp"
#include "pages/toggle_button_page.hpp"
#include "pages/toggle_switch_page.hpp"
#include "pages/tooltip_page.hpp"
#include "pages/tree_view_page.hpp"
#include "pages/vector_image_page.hpp"
#include "pages/wrap_page.hpp"

namespace gallery {
inline constexpr std::string_view kGroupOrder[] = {
    "按钮", "选择", "输入", "集合", "导航", "浮层", "反馈", "滚动", "布局", "媒体",
};

inline SvgDocument groupIcon(std::string_view group) {
    using style::StandardIcon;
    if (group == "按钮") {
        return style::standardIcon<StandardIcon::MousePointer>();
    }
    if (group == "选择") {
        return style::standardIcon<StandardIcon::Check>();
    }
    if (group == "输入") {
        return style::standardIcon<StandardIcon::Keyboard>();
    }
    if (group == "集合") {
        return style::standardIcon<StandardIcon::List>();
    }
    if (group == "导航") {
        return style::standardIcon<StandardIcon::Compass>();
    }
    if (group == "浮层") {
        return style::standardIcon<StandardIcon::Menu>();
    }
    if (group == "反馈") {
        return style::standardIcon<StandardIcon::Bell>();
    }
    if (group == "滚动") {
        return style::standardIcon<StandardIcon::ArrowUpDown>();
    }
    if (group == "布局") {
        return style::standardIcon<StandardIcon::LayoutGrid>();
    }
    if (group == "媒体") {
        return style::standardIcon<StandardIcon::Image>();
    }
    return style::standardIcon<StandardIcon::Folder>();
}

inline SvgDocument pageIcon(std::string_view name) {
    using style::StandardIcon;
    if (name == "Button" || name == "SplitButton" || name == "IconButton") {
        return style::standardIcon<StandardIcon::MousePointer>();
    }
    if (name == "ToggleButton" || name == "CheckBox") {
        return style::standardIcon<StandardIcon::Check>();
    }
    if (name == "SegmentedButton" || name == "LayoutList") {
        return style::standardIcon<StandardIcon::LayoutList>();
    }
    if (name == "Chip" || name == "TabItem") {
        return style::standardIcon<StandardIcon::Tag>();
    }
    if (name == "Fab") {
        return style::standardIcon<StandardIcon::Plus>();
    }
    if (name == "RadioButton") {
        return style::standardIcon<StandardIcon::CircleCheck>();
    }
    if (name == "ToggleSwitch" || name == "Slider" || name == "RangeSlider") {
        return style::standardIcon<StandardIcon::SlidersHorizontal>();
    }
    if (name == "ComboBox" || name == "Expander") {
        return style::standardIcon<StandardIcon::ChevronDown>();
    }
    if (name == "TextBox") {
        return style::standardIcon<StandardIcon::Pencil>();
    }
    if (name == "NumberBox") {
        return style::standardIcon<StandardIcon::Calculator>();
    }
    if (name == "SearchBox") {
        return style::standardIcon<StandardIcon::Search>();
    }
    if (name == "List" || name == "ListItem" || name == "Wrap") {
        return style::standardIcon<StandardIcon::List>();
    }
    if (name == "TreeView") {
        return style::standardIcon<StandardIcon::GitBranch>();
    }
    if (name == "Repeat") {
        return style::standardIcon<StandardIcon::RefreshCw>();
    }
    if (name == "VirtualRowsPanel" || name == "Row" || name == "Divider") {
        return style::standardIcon<StandardIcon::Rows2>();
    }
    if (name == "NavigationView") {
        return style::standardIcon<StandardIcon::Compass>();
    }
    if (name == "Frame" || name == "Border") {
        return style::standardIcon<StandardIcon::Box>();
    }
    if (name == "PageDemo") {
        return style::standardIcon<StandardIcon::FileText>();
    }
    if (name == "TabControl" || name == "Column") {
        return style::standardIcon<StandardIcon::Columns2>();
    }
    if (name == "TitleBar") {
        return style::standardIcon<StandardIcon::Monitor>();
    }
    if (name == "SplitView") {
        return style::standardIcon<StandardIcon::PanelLeft>();
    }
    if (name == "Menu" || name == "MenuItem") {
        return style::standardIcon<StandardIcon::Menu>();
    }
    if (name == "Dialog" || name == "DialogAction" || name == "Snackbar") {
        return style::standardIcon<StandardIcon::MessageSquare>();
    }
    if (name == "Tooltip") {
        return style::standardIcon<StandardIcon::Info>();
    }
    if (name == "Badge") {
        return style::standardIcon<StandardIcon::Flag>();
    }
    if (name == "ProgressBar") {
        return style::standardIcon<StandardIcon::Activity>();
    }
    if (name == "ProgressRing") {
        return style::standardIcon<StandardIcon::Loader>();
    }
    if (name == "Stack" || name == "ScrollContentPresenter") {
        return style::standardIcon<StandardIcon::LayoutDashboard>();
    }
    if (name == "Grid") {
        return style::standardIcon<StandardIcon::Grid3x3>();
    }
    if (name == "Canvas") {
        return style::standardIcon<StandardIcon::Paintbrush>();
    }
    if (name == "Dock") {
        return style::standardIcon<StandardIcon::PanelBottom>();
    }
    if (name == "ScrollViewer") {
        return style::standardIcon<StandardIcon::Move>();
    }
    if (name == "ScrollBar") {
        return style::standardIcon<StandardIcon::GripVertical>();
    }
    if (name == "TextBlock") {
        return style::standardIcon<StandardIcon::Type>();
    }
    if (name == "Image") {
        return style::standardIcon<StandardIcon::Image>();
    }
    if (name == "VectorImage") {
        return style::standardIcon<StandardIcon::FileImage>();
    }
    if (name == "Card") {
        return style::standardIcon<StandardIcon::LayoutGrid>();
    }
    return style::standardIcon<StandardIcon::FileText>();
}

struct Entry : PageInfo {
    bool (*navigate)(Frame&);
};

template <class T>
constexpr Entry entry() {
    return {T::info, [](Frame& frame) { return frame.navigateTo<T>(); }};
}

inline constexpr Entry catalog[] = {
    entry<ButtonPage>(),
    entry<SplitButtonPage>(),
    entry<ToggleButtonPage>(),
    entry<IconButtonPage>(),
    entry<SegmentedButtonPage>(),
    entry<ChipPage>(),
    entry<FabPage>(),
    entry<CheckBoxPage>(),
    entry<RadioButtonPage>(),
    entry<ToggleSwitchPage>(),
    entry<ComboBoxPage>(),
    entry<TextBoxPage>(),
    entry<SearchBoxPage>(),
    entry<NumberBoxPage>(),
    entry<SliderPage>(),
    entry<RangeSliderPage>(),
    entry<ListPage>(),
    entry<ListItemPage>(),
    entry<TreeViewPage>(),
    entry<NavigationViewPage>(),
    entry<FramePage>(),
    entry<PageDemo>(),
    entry<TabControlPage>(),
    entry<TitleBarPage>(),
    entry<SplitViewPage>(),
    entry<ExpanderPage>(),
    entry<MenuPage>(),
    entry<DialogPage>(),
    entry<TooltipPage>(),
    entry<SnackbarPage>(),
    entry<BadgePage>(),
    entry<ProgressBarPage>(),
    entry<ProgressRingPage>(),
    entry<BorderPage>(),
    entry<CardPage>(),
    entry<DividerPage>(),
    entry<RowPage>(),
    entry<ColumnPage>(),
    entry<StackPage>(),
    entry<WrapPage>(),
    entry<GridPage>(),
    entry<CanvasPage>(),
    entry<DockPage>(),
    entry<ScrollViewerPage>(),
    entry<TextBlockPage>(),
    entry<ImagePage>(),
    entry<VectorImagePage>(),
};

inline std::string normalizeSearch(std::string_view query) {
    constexpr std::string_view spaces = " \t\r\n";
    const auto first = query.find_first_not_of(spaces);
    if (first == query.npos) {
        return {};
    }
    std::string result(query.substr(first, query.find_last_not_of(spaces) - first + 1));
    for (char& ch : result) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return result;
}

inline std::vector<const Entry*> searchCatalog(std::string_view query) {
    std::istringstream input(normalizeSearch(query));
    std::vector<std::string> words;
    for (std::string word; input >> word;) {
        words.push_back(word);
    }
    std::vector<const Entry*> matches;
    for (const auto& item : catalog) {
        const auto fields = normalizeSearch(std::string(item.name) + " " + item.group + " " + item.description);
        if (std::ranges::all_of(words, [&](const auto& word) { return fields.find(word) != fields.npos; })) {
            matches.push_back(&item);
        }
    }
    return matches;
}
} // namespace gallery
