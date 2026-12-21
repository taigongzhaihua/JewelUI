#pragma once

#include <jewel/style/control_visual.hpp>
#include <jewel/ui/controls/tree_view.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class TreeViewPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TreeView",
        .group = "集合",
        .description = "展开、折叠层级条目，或点击箭头只切换展开状态。",
        .code = "TreeView().roots({docs}).selectedItem(reports.get())",
    };

    explicit TreeViewPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        Ref<TreeViewItem> docs = Ref<TreeViewItem>(new TreeViewItem("文档"));
        docs->icon(jewel::style::standardIcon<jewel::style::StandardIcon::Folder>());
        Ref<TreeViewItem> reports = Ref<TreeViewItem>(new TreeViewItem("报告"));
        reports->supportingText("最近 3 项");
        Ref<TreeViewItem> budget = Ref<TreeViewItem>(new TreeViewItem("预算表"));
        reports->items({budget});
        Ref<TreeViewItem> pictures = Ref<TreeViewItem>(new TreeViewItem("图片"));
        pictures->icon(iconDocument());
        docs->items({reports, pictures});
        docs->isExpanded(true);

        Ref<TreeViewItem> settings = Ref<TreeViewItem>(new TreeViewItem("设置"));
        settings->icon(jewel::style::standardIcon<jewel::style::StandardIcon::Settings>());

        TreeView tree;
        tree.roots({docs, settings})
            .selectedItem(reports.get())
            .onSelectionChanged([](TreeViewItem* item) {
                if (item != nullptr) {
                    log(LogLevel::Info, "treeview selected: " + item->header());
                }
            })
            .onItemInvoked([](TreeViewItem* item) {
                if (item != nullptr) {
                    log(LogLevel::Info, "treeview invoked: " + item->header());
                }
            });
        return Element(
            Column()
                .spacing(12.0f)
                .padding(Thickness::all(24.0f))
                .children({
                    text("TreeView", Scale::TitleLarge),
                    Element(std::move(tree))
                        .withProperty(Widget::MinWidthKey, 360.0f)
                        .withProperty(Widget::MaxWidthKey, 480.0f)
                        .withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left),
                }));
    }
};

} // namespace gallery
