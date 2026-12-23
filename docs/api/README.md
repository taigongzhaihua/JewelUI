# JewelUI 公开 API 使用手册

本手册面向使用 C++20 编写 Windows 桌面应用的开发者。先用下面的程序打开窗口，再按任务阅读各章。需要精确签名、重载、默认值或异常时，查阅由当前头文件生成的 HTML 参考。

| 任务 | 阅读入口 | 对应示例 |
| --- | --- | --- |
| 管理对象、订阅状态、跨线程更新 UI | [核心与绑定](core.md) | [输入联动](../../samples/control_gallery/pages/text_box_page.hpp) |
| 配置应用、管理窗口、等待对话框、显示提示 | [应用与窗口](window.md) | [窗口模式](../../samples/window_modes/main.cpp) |
| 构建界面、处理输入、选择控件、虚拟化长列表 | [布局与控件](controls.md) | [控件库](../../samples/control_gallery/main.cpp) |
| 自绘、命中测试、加载图像、布局文字 | [图形与文本](drawing.md) | [绘制示例](../../samples/hello_world/main.cpp) |
| 切换主题、替换模板、附加行为、驱动动画 | [样式与动画](customization.md) | [模板](../../samples/custom_button_template/main.cpp) · [动画](../../samples/animation_showcase/main.cpp) |

## 按类型查阅

下列专题解释调用时序、边界和组合方式。**全部类型**的成员、重载、参数、返回值和异常见下方生成的逐类型索引；专题不会取代头文件契约。

| 从这里开始 | 解决的问题 |
| --- | --- |
| [Object](core/Object.md) · [Ref 与 WeakRef](core/Ref.md) · [DispatcherObject](core/DispatcherObject.md) | 对象身份、回调中的所有权、在哪个线程销毁 |
| [ObservableObject](core/ObservableObject.md) · [Subscription](core/Subscription.md) | 聚合通知、首次回调、退订时机 |
| [Property](core/Property.md) · [Binding](core/Binding.md) · [Computed](core/Computed.md) | 可写状态、断开回退、派生值的动态依赖 |
| [ObservableCollection](core/ObservableCollection.md) | 下标边界、结构通知、列表汇总 |
| [Dispatcher](core/Dispatcher.md) · [Scheduler](core/Scheduler.md) · [Task](core/Task.md) | UI 队列、后台工作、取消和协程生命周期 |
| [Result](core/Result.md) · [AsyncValue](core/AsyncValue.md) | 区分失败和异常、刷新时保留旧值 |
| [后台汇总与 UI 更新](guides/background-summary.md) | 将线程池、取消、状态通知和关闭顺序放在一起验证 |
| [几何与边距](core/Geometry.md) · [输入事件](core/Input.md) | 半开边界、命中坐标、快捷键和文本输入 |
| [FrameClock](core/FrameClock.md) · [日志与版本](core/Diagnostics.md) | 帧时间、瞬时帧率、日志级别和版本诊断 |
| [Application 与启动配置](ui/Application.md) · [CommandLine](ui/CommandLine.md) | 命令行配置优先级、无窗口退出、异常处理 |
| [Window](ui/Window.md) · [WindowOptions](ui/WindowOptions.md) | 生命周期、窗口所有权、尺寸绑定、模态任务、屏幕坐标 |
| [TitleBar](controls/TitleBar.md) · [Tooltip](controls/Tooltip.md) | 无系统标题栏窗口操作、悬停与焦点提示 |
| [Element](ui/Element.md) · [Widget](ui/Widget.md) · [Component](ui/Component.md) | 从声明到实例、同级身份、状态更新和重建 |
| [PropertyDescriptor](ui/PropertyDescriptor.md) · [Command](ui/Command.md) | 控件属性读写、观察、绑定与命令调用 |
| [Control](ui/Control.md) · [ContentControl](ui/ContentControl.md) · [Panel](ui/Panel.md) | 可交互控件、单内容宿主和多子节点容器 |
| [LayoutEngine](ui/LayoutEngine.md) · [布局快照和结果](ui/LayoutSnapshot.md) | 约束、期望尺寸、排列、缓存和跨线程诊断 |
| [Row / Column / Stack](controls/Stack.md) · [Grid](controls/Grid.md) · [Dock](controls/Dock.md) · [Canvas](controls/Canvas.md) · [Wrap](controls/Wrap.md) | 线性排列、叠放、轨道分配、吸附、定位与折行 |
| [Border](controls/Border.md) · [Card](controls/Card.md) · [Divider](controls/Divider.md) | 内容表面、卡片变体和装饰分隔线 |
| [InputRouter](ui/InputRouter.md) · [FocusManager](ui/FocusManager.md) | 输入路由、指针捕获、Tab 顺序与焦点恢复 |
| [不打开窗口测试控件树](guides/ui-tree.md) | 通过公开接口验证布局、输入、键盘导航与取消 |
| [Button](controls/Button.md) · [IconButton](controls/IconButton.md) · [Fab](controls/Fab.md) · [SplitButton](controls/SplitButton.md) · [Menu](controls/Menu.md) · [Dialog](controls/Dialog.md) | 点击、图标切换、突出主操作、分段动作、菜单漫游、确认和取消 |
| [Snackbar](controls/Snackbar.md) · [SnackbarService](ui/SnackbarService.md) | 动作、计时、队列优先级、替换和合并 |
| [TextBlock](controls/TextBlock.md) · [TextBox](controls/TextBox.md) | 文本布局、占位符、光标、IME、撤销及双向绑定 |
| [CheckBox](controls/CheckBox.md) · [RadioButton](controls/RadioButton.md) · [ToggleButton / ToggleSwitch](controls/ToggleControls.md) · [SegmentedButton](controls/SegmentedButton.md) | 三态切换、开关、互斥分组与分段选择 |
| [NumberBox](controls/NumberBox.md) · [Slider](controls/Slider.md) · [RangeSlider](controls/RangeSlider.md) | 数值提交、连续取值和有序区间 |
| [Chip](controls/Chip.md) · [ProgressBar / ProgressRing](controls/Progress.md) | 紧凑过滤项与确定 / 不确定进度 |
| [Image](controls/Image.md) · [VectorImage](controls/VectorImage.md) | 位图画刷、SVG 文档和拉伸策略 |
| [ComboBox](controls/ComboBox.md) · [List](controls/List.md) · [ListItem](controls/ListItem.md) | 单项选择、用户回调、动态数据源、列表行排版和虚拟列表 |
| [ScrollViewer](controls/ScrollViewer.md) · [ScrollBar](controls/ScrollBar.md) · [ScrollContentPresenter](controls/ScrollContentPresenter.md) · [Page](controls/Page.md) · [Frame](controls/Frame.md) · [SplitView](controls/SplitView.md) · [Expander](controls/Expander.md) · [TreeView](controls/TreeView.md) · [TabControl](controls/TabControl.md) | 内容视口、滚动条同步、导航历史、侧边面板、可展开分组、层级树、页面保活与标签焦点 |
| [从输入到确认的完整应用](guides/editor.md) | 把绑定、命令、对话框和反馈串起来 |

## 第一个窗口

在已引入 JewelUI 源码目标的 CMake 工程中添加应用。使用普通可执行目标以匹配下面的 `main` 入口；源文件保存为 UTF-8。

```cmake
add_executable(my_app main.cpp)
target_compile_features(my_app PRIVATE cxx_std_20)
target_link_libraries(my_app PRIVATE JewelUI::jewel)
if(MSVC)
    target_compile_options(my_app PRIVATE /utf-8)
endif()
```

在 Windows 上，链接 `JewelUI::jewel` 的应用默认在 Debug 下保留控制台，其余配置使用图形子系统，启动时不创建控制台。所有配置共用标准 `main` 入口，无需另写 `WinMain`。

```cpp
#include <jewel/ui/application.hpp>
#include <jewel/ui/window.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/command.hpp>

class Demo final : public jewel::Application {
    jewel::Ref<jewel::Window> main_;

    void onStart() override {
        main_ = jewel::Ref<jewel::Window>(new jewel::Window());
        main_->title("JewelUI").resize(480.0f, 320.0f);
        main_->content(jewel::Element(jewel::Button("更改标题"))
            .withCommand(jewel::Command([this] {
                main_->title("已收到点击");
            })));
        main_->show();
    }
};

int main(int argc, char** argv) {
    return jewel::Application::run<Demo>(argc, argv);
}
```

点击按钮后，标题变成“已收到点击”。关闭最后一个窗口时应用默认退出。这里把窗口保存为成员，避免 `onStart()` 返回就释放它。按钮只描述内容，挂载后的实例由窗口树管理。

## 查阅逐符号参考

安装 Doxygen（已验证 1.14.0）和 Python 3.10+，确保两者在 `PATH` 中。从仓库根目录运行：

```powershell
python .\tools\generate_api.py
if ($LASTEXITCODE -eq 0) { code ..\JewelUI-build\api\markdown\README.md }
```

[生成器](../../tools/generate_api.py) 先运行 Doxygen，再从 XML 生成 Markdown。用 VS Code 的 Markdown 预览打开索引，按目录进入类、结构体、枚举或概念页；基类链接可追溯继承成员，受保护成员单独标注。命名空间页收录别名与自由函数。签名是 Doxygen 解析后的摘要，不应直接复制为声明。生成目录中的文件不手工编辑；修改公开注释后重新生成，以最新索引为准。

只需要 HTML 和 XML 时，无需 Python：

```powershell
doxygen .\docs\api\Doxyfile
if ($LASTEXITCODE -eq 0) { Start-Process ..\JewelUI-build\api\html\index.html }
```

生成过程不需要编译框架、运行应用或安装 Graphviz。输出在仓库同级的构建目录，修改头文件后重新运行即可。配置见 [Doxyfile](Doxyfile)。

版本提示：Doxygen 1.14.0 会把主模板的 `valueOr` 误列在 `Result<void>` 下并报告返回值警告。该特化没有此方法，Markdown 生成器按特化声明范围过滤这些成员。

- 知道类型名：在搜索框输入 `Window`，从成员列表进入 `showDialogAsync`，查看参数、返回值、异常及继承关系。
- 知道功能但不知道类型：按文件浏览 [公开头文件](../../include/jewel)。基础类型、控件和绘图接口主要在 `jewel`，动画在 `jewel::anim`，设计令牌在 `jewel::style`。
- 需要枚举、自由函数或模板：从命名空间或文件页查找，例如 `jewel::bindTwoWay`、`jewel::anim::parallel`。配置递归扫描 `.hpp`，包含未注释声明，排除 `detail` 目录和内部命名空间；出现于索引不表示每个符号都有完整说明。

[jewel.hpp](../../include/jewel/jewel.hpp) 方便使用常见基础接口，但没有直接包含全部控件。实际项目应显式包含用到的头文件。手册中的独立 C++ 片段均给出包含项；涉及窗口、控件或主题的函数应在应用 UI 线程调用。
