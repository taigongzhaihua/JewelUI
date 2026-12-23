# Page：可命名的页面内容容器

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/page.hpp) · [Frame](Frame.md) · [TabControl](TabControl.md)

`jewel::Page` 是带标题的 `ContentControl` 页面容器。它只负责容纳内容和提供可由宿主读取的标题，不负责导航历史、标签选中或标题栏绘制。需要前后导航时由 [Frame](Frame.md) 承载；并列页面由 [TabControl](TabControl.md) 承载。

```cpp
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>

jewel::Element makeHelpPage() {
    jewel::Page page;
    page.title("帮助")
        .padding(jewel::Thickness::all(16.0f))
        .children({jewel::Element(jewel::TextBlock("使用说明"))});
    return jewel::Element(page);
}
```

## 标题、内容与继承属性

`title(std::string)` 设置供 Frame、TabControl 或其他宿主读取的 UTF-8 标题；空字符串表示未提供标题。标题由 `Page::TitleProperty` 公开为属性，但 Page 不会把标题画在内容区域内。要显示页标题，应在宿主标题区或页面内容中放置相应文本控件。

页面继承 `ContentControl` 的内容管理能力，以及 `Widget` / `Control` 的布局、内边距、背景和可见性属性。内容按页面内容盒排列；未设置背景时透明，由宿主背景透出。设置显式背景后 Page 才绘制自己的背景。

可以直接继承 `Page`，在构造函数里调用 `content()` 声明内容，由 `frame.navigateTo<DetailsPage>()` 构造并保留实例。页面挂载后，`frame()` 返回最近的导航宿主；未挂载或不在 `Frame` 内时返回空指针。示例见 [FramePage](../../../samples/control_gallery/pages/frame_page.hpp)。

作为 Frame 或 TabControl 的页面时，页面描述由宿主管理，页面子树在首次显示时挂载。切换离开通常会隐藏并保留实例，而不是立即卸载；具体导航或标签生命周期见对应专题。页面属性和内容均在 UI 线程更新。
