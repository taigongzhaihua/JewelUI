#pragma once
#include <jewel/style/standard_icons.hpp>
#include <jewel/ui/controls/frame.hpp>

#include <algorithm>
#include <sstream>

#include "pages/animation_page.hpp"
#include "pages/async_page.hpp"
#include "pages/badge_page.hpp"
#include "pages/binding_page.hpp"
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
#include "pages/effects_page.hpp"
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
#include "pages/pipeline_page.hpp"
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
#include "pages/state_machine_page.hpp"
#include "pages/tab_control_page.hpp"
#include "pages/text_block_page.hpp"
#include "pages/text_box_page.hpp"
#include "pages/theme_page.hpp"
#include "pages/title_bar_page.hpp"
#include "pages/toggle_button_page.hpp"
#include "pages/toggle_switch_page.hpp"
#include "pages/tooltip_page.hpp"
#include "pages/tree_view_page.hpp"
#include "pages/vector_image_page.hpp"
#include "pages/wrap_page.hpp"

namespace gallery {
inline constexpr std::string_view kGroupOrder[] = {
    "框架", "按钮", "选择", "输入", "集合", "导航", "浮层", "反馈", "滚动", "布局", "媒体",
};

inline SvgDocument groupIcon(std::string_view group) {
    using style::StandardIcon;
    if (group == "框架") {
        return style::standardIcon<StandardIcon::Component>();
    }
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
    if (name == "Pipeline") {
        return style::standardIcon<StandardIcon::Code>();
    }
    if (name == "Binding") {
        return style::standardIcon<StandardIcon::Link>();
    }
    if (name == "Async") {
        return style::standardIcon<StandardIcon::Timer>();
    }
    if (name == "Animation") {
        return style::standardIcon<StandardIcon::Play>();
    }
    if (name == "Theme") {
        return style::standardIcon<StandardIcon::Palette>();
    }
    if (name == "Effects") {
        return style::standardIcon<StandardIcon::Paintbrush>();
    }
    if (name == "StateMachine") {
        return style::standardIcon<StandardIcon::GitMerge>();
    }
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
    const char* summary;
    bool (*navigate)(Frame&);
};

template <class T>
constexpr Entry entry(const char* summary) {
    return {T::info, summary, [](Frame& frame) { return frame.navigateTo<T>(); }};
}

inline constexpr Entry catalog[] = {
    entry<PipelinePage>("组合不可变元素与组件"),
    entry<BindingPage>("让模型自动驱动界面"),
    entry<AsyncPage>("后台计算与异步状态"),
    entry<AnimationPage>("非线性缓动与播放句柄"),
    entry<ThemePage>("主题令牌与无障碍设置"),
    entry<EffectsPage>("渐变、亚克力与阴影"),
    entry<StateMachinePage>("用转移表管理状态"),
    entry<ButtonPage>("点击执行命令"),
    entry<SplitButtonPage>("主操作与下拉菜单"),
    entry<ToggleButtonPage>("保留按钮选中状态"),
    entry<IconButtonPage>("用图标表示操作"),
    entry<SegmentedButtonPage>("在分段选项间切换"),
    entry<ChipPage>("添加快捷操作或筛选条件"),
    entry<FabPage>("突出浮动主操作"),
    entry<CheckBoxPage>("勾选多个独立选项"),
    entry<RadioButtonPage>("从一组中单选"),
    entry<ToggleSwitchPage>("立即开启或关闭设置"),
    entry<ComboBoxPage>("从下拉列表选择"),
    entry<TextBoxPage>("编辑文本并同步模型"),
    entry<SearchBoxPage>("输入和提交搜索词"),
    entry<NumberBoxPage>("输入数值与步进调整"),
    entry<SliderPage>("拖动滑块调节音量"),
    entry<RangeSliderPage>("选择区间的两个端点"),
    entry<ListPage>("选择和激活列表行"),
    entry<ListItemPage>("组合图标、标题与辅助文字"),
    entry<TreeViewPage>("展开多级树形数据"),
    entry<NavigationViewPage>("组织应用导航"),
    entry<FramePage>("切换页面与浏览历史"),
    entry<PageDemo>("承载页面标题和内容"),
    entry<TabControlPage>("切换标签页"),
    entry<TitleBarPage>("自定义窗口标题栏"),
    entry<SplitViewPage>("展开或收起侧栏"),
    entry<ExpanderPage>("按需展开详细内容"),
    entry<MenuPage>("显示菜单与右键操作"),
    entry<DialogPage>("请求用户确认"),
    entry<TooltipPage>("悬停显示操作提示"),
    entry<SnackbarPage>("显示短消息与撤销操作"),
    entry<BadgePage>("标记未读数量或状态"),
    entry<ProgressBarPage>("显示线性进度"),
    entry<ProgressRingPage>("显示环形进度"),
    entry<BorderPage>("添加边框与圆角"),
    entry<CardPage>("将相关内容分组"),
    entry<DividerPage>("分隔相邻内容"),
    entry<RowPage>("水平排列子项"),
    entry<ColumnPage>("垂直排列子项"),
    entry<StackPage>("叠放多层内容"),
    entry<WrapPage>("空间不足时自动换行"),
    entry<GridPage>("划分行列与跨列区域"),
    entry<CanvasPage>("按坐标放置子项"),
    entry<DockPage>("贴边布局与填充剩余空间"),
    entry<ScrollViewerPage>("滚动查看超出视口的内容"),
    entry<TextBlockPage>("展示和排版文本"),
    entry<ImagePage>("缩放与裁剪位图"),
    entry<VectorImagePage>("展示与着色矢量图"),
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
        const auto fields = normalizeSearch(std::string(item.name) + " " + item.group + " " +
                                            item.summary + " " + item.description);
        if (std::ranges::all_of(words, [&](const auto& word) { return fields.find(word) != fields.npos; })) {
            matches.push_back(&item);
        }
    }
    return matches;
}
} // namespace gallery
