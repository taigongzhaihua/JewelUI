#pragma once

#include <jewel/style/control_visual.hpp>
#include <jewel/ui/controls/tree_view.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class TreeViewPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "TreeView",
        .group = "集合",
        .description = "演示层级树的展开、折叠、选中与调用。",
        .sourcePath = "samples/control_gallery/pages/tree_view_page.hpp",
    };

    explicit TreeViewPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Ref<TreeViewItem> makeItem(const char* title) {
        return Ref<TreeViewItem>(new TreeViewItem(title));
    }

    Element treeElement(Element tree) {
        return std::move(tree) | MinWidth << 360.0f
            | MaxWidth << 480.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left;
    }

    std::vector<DemoCase> examples() {
        Ref<TreeViewItem> docs = makeItem("文档");
        docs->icon(jewel::style::standardIcon<jewel::style::StandardIcon::Folder>());
        Ref<TreeViewItem> reports = makeItem("报告");
        reports->supportingText("最近 3 项");
        Ref<TreeViewItem> budget = makeItem("预算表");
        reports->items({budget});
        Ref<TreeViewItem> pictures = makeItem("图片");
        pictures->icon(iconDocument());
        docs->items({reports, pictures});
        docs->isExpanded(true);
        Ref<TreeViewItem> settings = makeItem("设置");
        settings->icon(jewel::style::standardIcon<jewel::style::StandardIcon::Settings>());

        Element expanded = TreeView()
            | Roots << std::vector<Ref<TreeViewItem>>{docs, settings}
            | SelectedItem << reports
            | OnSelectionChanged << [](TreeViewItem* item) {
                  if (item != nullptr) {
                      log(LogLevel::Info, "treeview selected: " + item->header());
                  }
              }
            | OnItemInvoked << [](TreeViewItem* item) {
                  if (item != nullptr) {
                      log(LogLevel::Info, "treeview invoked: " + item->header());
                  }
              };

        Ref<TreeViewItem> folder = makeItem("项目");
        Ref<TreeViewItem> src = makeItem("src");
        Ref<TreeViewItem> readme = makeItem("README.md");
        folder->items({src, readme});
        folder->isExpanded(false);
        Element collapsed = TreeView()
            | Roots << std::vector<Ref<TreeViewItem>>{folder}
            | OnSelectionChanged << [](TreeViewItem* item) {
                  if (item != nullptr) {
                      log(LogLevel::Info, "treeview selected: " + item->header());
                  }
              }
            | OnItemInvoked << [](TreeViewItem* item) {
                  if (item != nullptr) {
                      log(LogLevel::Info, "treeview invoked: " + item->header());
                  }
              };

        return {
            demoCase(
                "展开的层级树",
                "docs->items({reports, pictures});\n"
                "docs->isExpanded(true);\n"
                "TreeView() | Roots << roots\n"
                "    | SelectedItem << reports",
                treeElement(std::move(expanded)),
                "点击箭头展开/折叠，点击条目选择，双击或回车调用。"),
            demoCase(
                "折叠的层级树",
                "folder->items({src, readme});\n"
                "folder->isExpanded(false);\n"
                "TreeView() | Roots << roots",
                treeElement(std::move(collapsed)),
                "折叠后只显示根节点，子项在展开时挂载。"),
        };
    }
};

} // namespace gallery
