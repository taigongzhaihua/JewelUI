#pragma once
#include <jewel/ui/controls/frame.hpp>

#include "pages/badge_page.hpp"
#include "pages/border_page.hpp"
#include "pages/button_page.hpp"
#include "pages/canvas_page.hpp"
#include "pages/card_page.hpp"
#include "pages/check_box_page.hpp"
#include "pages/chip_page.hpp"
#include "pages/column_page.hpp"
#include "pages/combo_box_page.hpp"
#include "pages/dialog_action_page.hpp"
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
#include "pages/menu_item_page.hpp"
#include "pages/menu_page.hpp"
#include "pages/navigation_view_page.hpp"
#include "pages/number_box_page.hpp"
#include "pages/page_demo.hpp"
#include "pages/progress_bar_page.hpp"
#include "pages/progress_ring_page.hpp"
#include "pages/radio_button_page.hpp"
#include "pages/range_slider_page.hpp"
#include "pages/repeat_page.hpp"
#include "pages/row_page.hpp"
#include "pages/scroll_bar_page.hpp"
#include "pages/scroll_content_presenter_page.hpp"
#include "pages/scroll_viewer_page.hpp"
#include "pages/search_box_page.hpp"
#include "pages/segmented_button_page.hpp"
#include "pages/slider_page.hpp"
#include "pages/snackbar_page.hpp"
#include "pages/split_button_page.hpp"
#include "pages/split_view_page.hpp"
#include "pages/stack_page.hpp"
#include "pages/tab_control_page.hpp"
#include "pages/tab_item_page.hpp"
#include "pages/text_block_page.hpp"
#include "pages/text_box_page.hpp"
#include "pages/title_bar_page.hpp"
#include "pages/toggle_button_page.hpp"
#include "pages/toggle_switch_page.hpp"
#include "pages/tooltip_page.hpp"
#include "pages/tree_view_page.hpp"
#include "pages/vector_image_page.hpp"
#include "pages/virtual_rows_panel_page.hpp"
#include "pages/wrap_page.hpp"

namespace gallery {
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
    entry<RepeatPage>(),
    entry<VirtualRowsPanelPage>(),
    entry<NavigationViewPage>(),
    entry<FramePage>(),
    entry<PageDemo>(),
    entry<TabControlPage>(),
    entry<TabItemPage>(),
    entry<TitleBarPage>(),
    entry<SplitViewPage>(),
    entry<ExpanderPage>(),
    entry<MenuPage>(),
    entry<MenuItemPage>(),
    entry<DialogPage>(),
    entry<DialogActionPage>(),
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
    entry<ScrollBarPage>(),
    entry<ScrollContentPresenterPage>(),
    entry<TextBlockPage>(),
    entry<ImagePage>(),
    entry<VectorImagePage>(),
};
} // namespace gallery
