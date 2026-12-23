# Window：窗口状态、布局和模态关系

[手册](../README.md) · [公开声明](../../../include/jewel/ui/window.hpp) · [配置字段](WindowOptions.md) · [窗口示例](../../../samples/window_modes/main.cpp)

`#include <jewel/ui/window.hpp>`。继承链：`Widget` → `Control` → `ContentControl` → `Window`。窗口既是原生呈现目标，也是单内容控件树的根。用 `content(Element)` 描述界面，或 `content(Ref<Widget>)` 挂载已有实例。多个兄弟控件先放进同一个布局容器。

## 构造和状态转换

`explicit Window(WindowOptions options = {})` 使用当前线程的调度器。`Window(WindowOptions options, Dispatcher& dispatcher)` 用于显式选择调度器；它不会替代应用提供的平台和渲染服务。所有操作限 UI 线程，窗口不可复制。建议把 `Ref<Window>` 保存在应用或页面成员中；不能仅靠 `activeWindow()` 的借用指针维持生命周期。

| 当前状态 | `prepare()` | `show()` | `hide()` | `close()` |
| --- | --- | --- | --- | --- |
| 刚构造 | 创建资源、挂载内容并完成首次布局，仍不可见 | 先准备再显示 | 不创建资源 | 终止该窗口 |
| 已准备，未显示 | 无操作 | 显示 | 仍不可见 | 释放已准备的资源 |
| 可见 | 不隐藏 | 再次请求显示，是否激活取决于选项 | 保留资源、隐藏原生窗口 | 进入关闭状态 |
| 已隐藏 | 不重新创建 | 重用窗口 | 保持隐藏 | 进入关闭状态 |
| 已关闭 | 抛 `Error` | 抛 `Error` | 不能恢复 | 无操作 |

`prepare()`、`show()` 均返回 `Window&`。关闭后再次打开会报 `ErrorCode::InvalidHandle`，缺少运行中的应用服务会报 `Internal`，创建设备资源失败也会传出 `Error`。隐藏适合稍后重新显示；关闭只用于结束生命周期。

`isVisible()` 为假可能是尚未显示、隐藏或关闭。用 `isClosed()` 区分终态；消息回调里调用 `close()` 时标记先改变，原生销毁可能等派发返回。`isActive()` 判断是否为应用活动窗口；`isOverlay()` 只判断是否配置了 `owner`，不是对 `WindowMode::Popup` 的测试。

## 测量后定位

```cpp
#include <jewel/ui/window.hpp>

void showInBottomRight(jewel::Window& window) {
    window.prepare();
    const auto area = window.workArea();
    window.position({area.right() - window.width() - 16.0f,
                     area.bottom() - window.height() - 16.0f});
    window.show();
}
```

用于已设置内容、尚未显示的窗口。`workArea()` 没有原生窗口时返回空矩形，所以不能把 `prepare()` 移到定位之后。这里预留的是客户区到工作区的 16 DIP，不是外框到屏幕的物理像素数。多显示器的工作区原点可能为负。

| 方法或属性 | 读取和写入的准确含义 |
| --- | --- |
| `options() const` | 返回内部配置的只读引用，不是冻结的初始副本。需比较历史值时主动复制 |
| `title(std::string)` / `title() const` | 写入返回自身，读取返回字符串引用。`TitleProperty` 类型是 `PropertyDescriptor<std::string>`，更新系统标题不触发内容布局 |
| `resize(float width, float height)` / `width()`、`height()` | 改客户区尺寸而非外框。`ClientSizeProperty` 类型是 `PropertyDescriptor<Size>`，变更触发重新测量，平台调整后的实际尺寸会回写 |
| `position(Point)` / `position()` | 写入屏幕 DIP，未创建时先记录；读取优先使用原生位置，否则配置位置或原点 |
| `workArea()` / `drag()` | 当前显示器工作区；在自绘标题区按下指针后调用 `drag` 开始系统拖动，不在每个移动事件中重复调用 |
| `layoutPending()` | 仍有布局未完成。不要在 UI 线程循环等待它变为假，否则会阻塞下一帧 |

### 把标题和客户区尺寸接到模型

```cpp
#include <jewel/core/binding.hpp>
#include <jewel/ui/window.hpp>

struct DocumentWindowState {
    jewel::Property<std::string> title{"未命名"};
    jewel::Property<jewel::Size> size{jewel::Size{800.0f, 600.0f}};
    void connect(jewel::Window& window) {
        window.bindProperty(jewel::Window::TitleProperty, jewel::bind(title));
        window.bindProperty(jewel::Window::ClientSizeProperty, jewel::bindTwoWay(size));
    }
};
```

模型至少覆盖绑定使用期。标题由模型单向驱动，保存文档后用 `title.set(...)`。尺寸是双向的，用户拖动边框后可读 `size.get()`；不要再在尺寸观察回调里无条件重复调用 `resize()`。

## 两条独立的模态路径

**独立窗口**使用 `Task<DialogOutcome> showDialogAsync(const Window* owner = nullptr)`。在子窗口调用。空参数选择活动窗口；所有者是自身、已经关闭或不存在时不会禁用其他窗口。需要严格模态时先验证所有者，再显式传参。已关闭的子窗口抛 `InvalidHandle`，同一窗口重复进入模态抛 `InvalidArgument`，两者在返回任务前就可能发生。

`close(DialogResult result = DialogResult::None)` 结束该窗口，等待方从 `DialogOutcome::result` 取结果。用户取消、所有者关闭与主动 `close()` 的默认值并不等价。`data` 是 `std::any`，不要假定它携带某种类型。保存任务直至完成；关闭可能恢复等待者，而等待者可能释放子窗口。见[协程示例](../window.md)。

**窗内确认**使用 `presentDialog(Ref<Dialog>)`，通过 `closeDialog(result)` 只结束当前卡片。`isDialogOpen()` 和 `currentDialog()` 查询它；后者不增加引用计数。打开新卡片会先以 `None` 结束旧卡片，关闭后恢复焦点。详见 [Dialog](../controls/Dialog.md)。

## 浮层、消息和宿主接口

| 调用 | 生命周期与边界 |
| --- | --- |
| `showFlyout(Widget& host)`、`showContextMenu(Widget& host)` | 打开宿主配置的内容；上下文菜单以控件右下角为锚点。二者共用 `hideFlyout()` |
| `showSubmenu(Widget& host, const Ref<Widget>& content, Rect anchor)` | `anchor` 用本窗口客户区 DIP。`hideSubmenu()` 只关闭下一级；Esc 后需重新查询 `isSubmenuOpen()` |
| `showSnackbar(Ref<Snackbar>)`、`dismissSnackbar(result)` | 直接管理单条[消息](../controls/Snackbar.md)，`isSnackbarOpen()` 不包含正在收起的状态，`currentSnackbar()` 可能仍返回借用指针 |
| `capabilities()` | 查询系统支持；`setCornerPreference`、`setBackdrop`、`setBorderColor`、`setDarkTitleBar` 仅在支持时生效。传 `std::nullopt` 恢复系统边框色 |
| `animationScheduler()` | 借用窗口级动画调度器。窗口驱动帧，不能自行销毁调度器 |
| `reportImeCaret(Rect rect)` | 自定义编辑器提交客户区 DIP 光标矩形供输入法定位；空矩形表示无光标，原生窗口不存在时不提交 |
| `typeId()` | 返回运行时类型标识，区别于实例地址和原生窗口句柄 |

`presentDialog` 和 `showSnackbar` 遇到空引用均不操作；传入非空对象但窗口已关闭时抛 `Error{InvalidHandle, …}`。弹层回调可能同步替换窗口内容；跨回调保存状态时应用 `Ref` 或 `WeakRef`，不要保存查询所得的裸指针。
