# 06 · 平台层：抽象与 Windows 实现

本分册定义 JewelUI 如何与操作系统交互，以及如何在不改动公开 API 的前提下扩展新平台。首个实现为 Windows 10/11（Win32），抽象接口为 Linux/macOS 预留。

---

## 1. 边界原则

1. **公开头文件零平台类型**：`HWND`、`HINSTANCE`、`VkSurfaceKHR` 等只出现在 `src/platform` 与 `src/render` 内部。
2. **平台层只做系统交互**：窗口、输入、DPI、IME、剪贴板、拖放、文件对话框、主题、电源、显示器信息；不包含 UI 逻辑。
3. **UI 线程拥有窗口**：所有 `HWND` 操作在 UI 线程；渲染线程只使用渲染表面。
4. **表面创建与使用分离**：UI 线程只提供原生窗口句柄；渲染线程使用该句柄创建 `VkSurfaceKHR`，并负责 acquire/present 与最终销毁；同步通过内部队列。
5. **可替换**：CMake 选择平台目标；上层只依赖抽象接口。

---

## 2. 抽象接口

```cpp
namespace jewel::platform {

struct NativeHandle { void* value = nullptr; };

struct WindowDesc {
    std::string title;
    Size size{960.0f, 640.0f};
    Size minSize{320.0f, 240.0f};
    WindowMode mode = WindowMode::Normal;
    bool resizable = true;
    bool layered = false;                 // Borderless/Popup
    bool centered = true;
    bool alwaysOnTop = false;
    WindowBackdrop backdrop = WindowBackdrop::Auto;
    std::optional<Color> borderColor;     // 公开 Brush 解析出的纯色；Win11+ DWM
    WindowCornerPreference corner = WindowCornerPreference::Default;
};

struct DisplayInfo {
    Rect workArea;                        // DIP
    float dpiScale;
    bool hdr;
    std::string name;
};

class IInputSink {
public:
    virtual ~IInputSink();
    virtual void onPointerEvent(const PointerEvent&) = 0;
    virtual void onKeyEvent(const KeyEvent&) = 0;
    virtual void onTextEvent(const TextEvent&) = 0;
    virtual void onImeEvent(const ImeEvent&) = 0;
    virtual void onFocusEvent(const FocusEvent&) = 0;
    virtual void onDpiChanged(float scale) = 0;
    virtual void onThemeChanged(ThemeMode mode) = 0;
    virtual void onCloseRequested() = 0;
    virtual void onResized(Size size) = 0;
};

class IWindow {
public:
    virtual ~IWindow();

    virtual NativeHandle nativeHandle() const = 0;
    virtual void show() = 0;
    virtual void hide() = 0;
    virtual void close() = 0;

    virtual void setTitle(std::string_view title) = 0;
    virtual void setSize(Size size) = 0;
    virtual void setAlwaysOnTop(bool topmost) = 0;
    virtual Size size() const = 0;
    virtual float dpiScale() const = 0;
    virtual DisplayInfo display() const = 0;

    virtual void setInputSink(IInputSink* sink) = 0;
    virtual bool setBackdrop(WindowBackdrop backdrop) = 0;   // false = 不支持
    virtual WindowBackdrop effectiveBackdrop() const = 0;
    virtual bool setBorderColor(std::optional<Color> color) = 0; // 内部：由公开 SolidBrush 解析
    virtual std::optional<Color> effectiveBorderColor() const = 0;
    virtual bool setCornerPreference(WindowCornerPreference corner) = 0;
    virtual WindowCapabilities capabilities() const = 0;

    // 由渲染线程调用；instance/surface 为不透明句柄，不修改窗口状态
    virtual NativeHandle createSurface(NativeHandle instance) = 0;
    virtual void destroySurface(NativeHandle surface) = 0;
};

class IPlatform {
public:
    virtual ~IPlatform();

    virtual Result<void> initialize(const PlatformInit& init) = 0;
    virtual void shutdown() = 0;

    virtual std::unique_ptr<IWindow> createWindow(const WindowDesc& desc) = 0;
    virtual WindowCapabilities windowCapabilities(const WindowDesc& desc) const = 0; // 创建前查询

    virtual void runMessageLoop() = 0;             // 阻塞直到 quit()
    virtual void quit(int exitCode) = 0;

    virtual IClipboard& clipboard() = 0;
    virtual IFileDialogs& fileDialogs() = 0;
    virtual IThemeWatcher& themeWatcher() = 0;
    virtual IMonitors& monitors() = 0;
    virtual IAccessibility* accessibility() = 0;   // 可选
};
```

- 以上接口位于 `src/platform/api`，不属于公开 API；平台实现者通过内部 SDK 编译。
- 输入事件结构位于 `src/core/input.hpp`（内部），由 UI 框架解释为公开的 `PointerEventArgs` 等。
- `IWindow::createSurface` 的参数与返回值均为不透明句柄，避免平台层依赖 Vulkan 类型；Vulkan 后端在内部转换为 `VkSurfaceKHR`。该方法由渲染线程调用，平台实现只读取窗口句柄，不做窗口状态变更。
- 平台层接收的是已解析的 `WindowBackdrop`；`Auto` 由 Application/Theme 解析后传入。
- 公开层窗口边框是 `Window::borderBrush(std::optional<Brush>)`；平台层只接收解析后的纯色 `Color`，因为 DWM 仅接受 `COLORREF`。Color 出现在内部平台接口中，不构成公开 API 的着色例外。

### 2.1 当前实现范围（M0-S0.5）

S0.5 只落地"窗口壳"所需的最小闭合回路：创建窗口、显示、消息循环、退出、输入翻译。上表接口是目标形态，逐项按里程碑补齐，未实现的成员此时不声明（而非留空实现）。

| 接口 | 已实现 | 待补齐 |
| --- | --- | --- |
| `NativeHandle` | 全部（封装 `HWND`） | — |
| `WindowDesc` | `title`、`size`、`minSize`、`mode`、`resizable`、`centered`、`alwaysOnTop` | `layered`、`backdrop`、`borderColor`、`corner`（S0.6–S0.7） |
| `IWindow` | `nativeHandle`、`show`/`hide`/`close`/`isClosed`、`setTitle`/`setSize`/`setAlwaysOnTop`、`size`/`clientSize`/`dpiScale`/`display`、`setInputSink`、`createSurface`/`destroySurface`（S0.6） | `setBackdrop`/`setBorderColor`/`setCornerPreference`/`capabilities`（S0.7） |
| `IInputSink` | `onPointerEvent`/`onKeyEvent`/`onTextEvent`/`onFocusEvent`/`onDpiChanged`/`onResized`/`onCloseRequested` | `onImeEvent`（S3.x）、`onThemeChanged`（S0.7） |
| `IPlatform` | `initialize`、`shutdown`、`createWindow`、`runMessageLoop`、`quit` | `windowCapabilities`、`fileDialogs`、`themeWatcher`、`monitors`、`accessibility` |
| 自由函数 | `createPlatform()`、`commandLineArguments()`、`decodeImageFromFile()`/`decodeImageFromMemory()`（S1.2，WIC）、`findSystemFontFamily()`/`systemFontFamilyNames()`/`systemFontCandidates()`/`readFontFile()`（S2.2，DirectWrite）、`readClipboardText()`/`hasClipboardText()`/`writeClipboardText()`（`src/platform/api/clipboard.hpp`，纯文本） | 文件对话框、剪贴板里的图片/自定义格式 |
实现约定：

- `Size`/`Point`/`Rect` 暂定义在内部头 `src/platform/api/display.hpp`；S1.1 引入公开几何类型后统一，避免当下就固化错误的公开形态。
- 消息循环当前为阻塞 `GetMessageW` + `Translate/DispatchMessageW`，`WM_QUIT` 或最后一个窗口销毁即返回；`MsgWaitForMultipleObjectsEx` 与 Dispatcher 唤醒事件在 S0.7 接入 `Application`（含帧驱动）时替换。
- `quit()` 记录 `initialize()` 时的 UI 线程 ID 并 `PostThreadMessageW(uiThreadId, WM_QUIT, ...)`；`PostQuitMessage` 只对调用线程的队列生效，跨线程调用不会唤醒消息循环。
- `WindowMode` 均按 §4.2 创建：`Normal`/`ToolWindow` 用 `WS_OVERLAPPEDWINDOW`，`TitleBarless` 用 `WS_POPUP | WS_THICKFRAME | WS_SYSMENU`，`Borderless` 用 `WS_POPUP`，`Popup` 额外加 `WS_EX_TOOLWINDOW`。自绘标题栏所需的 `WM_NCCALCSIZE`/`WM_NCHITTEST`/`WM_GETMINMAXINFO` 命中测试在 S0.7 随自定义标题栏实现。
- 输入在 UI 线程翻译：鼠标消息 → `PointerEvent`（坐标为 DIP，滚轮按行折算），`WM_CHAR` 的 UTF-16 码元转 UTF-8 交给 `TextEvent`，`WM_SETFOCUS`/`WM_KILLFOCUS` → `FocusEvent`。`WM_DPICHANGED` 应用建议矩形并回传新的缩放比。
- **剪贴板**（`src/platform/api/clipboard.hpp` + `win32_clipboard.cpp`）：只做纯文本，读写都从 `OpenClipboard` 开始——同一时刻只有一方能持有剪贴板，所以失败时按 8 ms 间隔重试 5 次再放弃，避免在按键处理里长时间阻塞。写入先 `EmptyClipboard` 再 `SetClipboardData(CF_UNICODETEXT)`（`GlobalAlloc` 的字节数含结尾 NUL，`SetClipboardData` 失败时要自己 `GlobalFree`）；读取优先 `CF_UNICODETEXT`，只有 `CF_TEXT` 的老程序按 `CP_ACP` 解码。UI 层通过 `src/ui/clipboard.hpp` 调它，那里留了一个测试用的替换接缝：单元测试不碰用户真正的剪贴板。
- 平台层不缓存显示器与主题状态：`display()` 每次按 `MonitorFromWindow` 现查，避免多显示器热插拔后的陈旧数据。
- 几何类型（`Point`/`Size`/`Rect`）来自基础模块 `jewel/core/geometry.hpp`，平台层不再维护自己的副本；DIP↔像素只保留 `pixelsToDip`/`dipToPixels` 与 `kReferenceDpi`（96）三个定义。
- 表面创建（S0.6）：`createSurface(VkInstance)` 由渲染线程调用，Win32 实现只读取 `HWND`、用 `GetModuleHandleW` 作 `hinstance`，`vulkan-1.dll` 在首次使用时加载；Vulkan 声明只出现在 `win32_surface.cpp`，窗口接口保持不透明句柄。`destroySurface` 复用创建时记录的实例。
- 命令行（S0.7）：`platform::commandLineArguments()` 用 `CommandLineToArgvW(GetCommandLineW())` 取全进程参数并转 UTF-8（首元素为可执行文件路径），供 `Application::run()` 在未收到 `argc/argv` 时使用；解析发生在平台与渲染初始化之前。
- 绘制归属（S0.7 修复）：GPU 呈现的窗口类不注册背景画刷、也不带 `CS_HREDRAW|CS_VREDRAW`，`WM_ERASEBKGND` 直接返回 1，`WM_PAINT` 只用 `BeginPaint/EndPaint` 校验更新区。否则拖动缩放时系统会用类画刷重绘客户区，在交换链重建的空档闪出纯色。
- 图片解码（S1.2）：内部接口 `src/platform/api/image_codec.hpp` 声明 `decodeImageFromFile/decodeImageFromMemory`，Win32 实现 `win32_image.cpp` 用 WIC（`windowscodecs.lib`），输出统一为直通 RGBA8；图形层完全不出现 WIC/OS 类型，换平台只需替换该实现。
- 字体数据库（S2.2）：内部接口 `src/platform/api/font_database.hpp` 提供 `findSystemFontFamily`（按名称/别名查族，返回每个 face 的文件、faceIndex、字重、字宽、斜体标志）、`systemFontFamilyNames`、`systemFontCandidates(FontRole)`（按角色返回已安装的候选族，顺序即平台偏好）与 `readFontFile`（UTF-8 路径 → 字节）。Win32 实现 `win32_fonts.cpp` 用 DirectWrite（`dwrite.lib`）：`FindFamilyName` 接受本地化别名，face 的文件路径通过 `IDWriteFontFile::GetLoader` 取回 loader 后 `QueryInterface(IDWriteLocalFontFileLoader)` + `GetFilePathFromKey` 得到——DirectWrite 的引用键是**不透明二进制**（形如一段校验头 + `*SEGOEUI.TTF`），不能直接当作宽字符串路径，早期按宽字符串解读时拿到的全是乱码路径。字体无法提供本地路径（自定义 loader、应用包内字体）时该 face 被跳过。`readFontFile` 留在平台层，因为 Windows 上 UTF-8 路径必须先转宽字符再 `CreateFileW`；文本层只处理 UTF-8。COM 辅助（`ComPtr`/`ComScope`/`hex`）抽到 `win32_com.hpp`，WIC 与 DirectWrite 共用；两个实现都在每次调用内建立 `ComScope`，因此文本层不必假设调用线程已初始化 COM。

---

## 3. 消息循环与帧调度

```text
UI 线程：
  loop:
    MsgWaitForMultipleObjectsEx(dispatcherWakeEvent, frameEvent, ...)
    while PeekMessage: Translate/Dispatch
    dispatcher.drain()
    if (frameDue) tickFrame()
    if (quitRequested) break
```

- Dispatcher 的唤醒事件让跨线程 `post` 立即打破消息等待，避免定时轮询。
- 帧调度由渲染线程的 `FrameClock` 驱动：渲染线程完成呈现后发布下一帧时间；UI 线程按需构建。
- 无输入/动画/脏区时可等待更久（省电）。
- 所有定时器由 Dispatcher 管理，不直接使用 `SetTimer`（精度不足）。

---

## 4. Windows 实现

### 4.1 初始化

- COM 初始化：`CoInitializeEx(COINIT_APARTMENTTHREADED)`（UI 线程）。
- DPI：清单声明 **Per-Monitor V2**；运行时校验 `SetProcessDpiAwarenessContext`。
- 命令行：优先 `GetCommandLineW` + `CommandLineToArgvW` 获取 Unicode 参数，转换为 UTF-8；`argv` 作为回退；解析在窗口/渲染初始化前完成。
- 窗口类注册：`WNDCLASSEX`，`CS_HREDRAW | CS_VREDRAW`（自绘时按需），光标/图标/背景。
- 沉浸式暗色模式与 DWM 属性在窗口创建后设置。
- 创建顺序：按 `WindowMode` 创建 HWND → 设置暗色/边框画刷/背景/圆角 → 创建 Surface/Swapchain → 首次呈现；DWM 设置失败则回退并记录能力。

### 4.2 窗口

| 能力 | 实现 |
| --- | --- |
| `Normal` | `WS_OVERLAPPEDWINDOW` + 系统非客户区 |
| `TitleBarless` | `WS_THICKFRAME` + `WS_SYSMENU` 等（无 `WS_CAPTION`），或 `WS_OVERLAPPEDWINDOW` + `WM_NCCALCSIZE` 保留 frame insets；`WM_NCHITTEST` 返回 `HTCAPTION`/`HTCLIENT`；`WM_GETMINMAXINFO` 处理最大化边距 |
| `Borderless` | `WS_POPUP`；可选 `WS_EX_LAYERED`；自绘缩放/拖拽/阴影 |
| `Popup` | `WS_POPUP` + `WS_EX_TOOLWINDOW`，owner/置顶，不进入任务栏 |
| `ToolWindow` | `WS_EX_TOOLWINDOW`，保留系统标题栏，不进入任务栏 |
| 置顶 | `WS_EX_TOPMOST` / `SetWindowPos(HWND_TOPMOST)`；可运行时切换 |
| 边框画刷 | 公开层 `SolidBrush` 解析为 `COLORREF`；`DWMWA_BORDER_COLOR`（Win11 build 22000+）；`DWMWA_COLOR_NONE` 隐藏、`DWMWA_COLOR_DEFAULT` 默认；非纯色画刷拒绝 |
| 圆角/阴影 | `DWMWA_WINDOW_CORNER_PREFERENCE`（Win11）；`DwmExtendFrameIntoClientArea`；系统阴影 |
| Mica/Acrylic/Tabbed | `DWMWA_SYSTEMBACKDROP_TYPE`（Win11 22H2 / build 22621+）；失败回退纯色 |
| 分层窗口 | `WS_EX_LAYERED`；逐像素 Alpha 与 Vulkan 交换链能力相关，失败回退不透明 |
| 暗色标题栏 | `DWMWA_USE_IMMERSIVE_DARK_MODE` |
| 最小化/恢复 | 暂停 swapchain；恢复时重建 |
| 窗口缩放 | `WM_SIZE` → 立即更新逻辑尺寸/ViewportState；渲染线程异步重建 swapchain；布局异步 |
| 多显示器 | `WM_DPICHANGED`、`MonitorFromWindow`、工作区 |
| 模态/拥有 | `SetWindowLongPtr(GWLP_HWNDPARENT)` + 禁用所有者 |

自定义标题栏要点：

- 拖拽区域、双击最大化、右键系统菜单、Snap Layouts 悬停。
- 系统按钮（最小化/最大化/关闭）使用 `WM_SYSCOMMAND`。
- 最大化时客户区需补偿边框厚度（`WM_GETMINMAXINFO` + `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)`）。
- 高 DPI 下非客户区按 `WM_DPICHANGED` 建议矩形调整。
- 自绘标题栏的窗口操作（`TitleBar` 控件经 `Window` 调用）：`IWindow` 提供
  `minimize()`/`maximize()`/`restore()`/`isMaximized()`/`isMinimized()`/`showSystemMenu(Point)`；
  Win32 用 `ShowWindow(SW_MINIMIZE/SW_MAXIMIZE/SW_RESTORE)`、`IsZoomed`/`IsIconic` 与
  `GetSystemMenu` + `TrackPopupMenu(TPM_RETURNCMD)`（再 `PostMessage(WM_SYSCOMMAND)`）实现。
  `Window::drag()` 沿用 `WM_NCLBUTTONDOWN` + `HTCAPTION` 的系统移动循环；`WM_SIZE` 把平台状态
  同步回 `Window` 并让内容重绘。Snap Layouts 的 `WM_NCHITTEST` → `HTMAXBUTTON` 区域尚未接入。

边框/背景能力：

- 版本探测：`RtlGetVersion`/`IsWindows11` + `DwmSetWindowAttribute` 返回值；Win10 及以下 `Mica`/`Acrylic`/`Tabbed`/`BorderBrush` 均视为不支持。
- `DWMWA_BORDER_COLOR` 仅影响系统边框；`Borderless`/`Popup` 没有系统边框，需用 SDF `Border` 绘制。
- `DWMWA_SYSTEMBACKDROP_TYPE` 与 `WS_EX_LAYERED` 组合可能不受支持；优先显式 backdrop，失败回退 `None`。
- `capabilities()` 在 `show()` 前提供平台/后端静态能力（OS build、交换链 alpha、分层支持），`show()` 后刷新为窗口实际能力并缓存；DPI/系统版本变化时刷新。
- 不支持的设置返回 `false` 并记录诊断；不得静默改变窗口模式。

### 4.3 DPI

- `GetDpiForWindow` 获取当前 DPI；缩放因子 = DPI / 96。
- `WM_DPICHANGED` 携带建议窗口矩形；立即更新视口/DPI，布局异步重算并重建字号相关缓存。
- 非客户区缩放：Per-Monitor V2 下由系统处理；自绘标题栏自行缩放。
- 光标/命中测试坐标统一转换为 DIP。
- 跨显示器拖动时字体光栅化按新 DPI 重建（字形缓存键包含 DPI 桶）。

### 4.4 输入

| 输入 | 消息 | 处理 |
| --- | --- | --- |
| 鼠标 | `WM_MOUSEMOVE`、`WM_LBUTTONDOWN` 等 | 转换为 PointerEvent；`EnableMouseInPointer(TRUE)` 统一到 WM_POINTER |
| 触摸/笔 | `WM_POINTERDOWN/UPDATE/UP` | 压力、倾斜、接触面积；指针捕获 `SetCapture` |
| 滚轮 | `WM_MOUSEWHEEL`、`WM_POINTERWHEEL` | 水平/垂直滚动；精度滚动 |
| 键盘 | `WM_KEYDOWN/UP`、`WM_CHAR` | 虚拟键 → 物理键映射；死键处理 |
| 文本 | `WM_CHAR` / TSF | UTF-16 → UTF-8；IME 组合 |
| 焦点 | `WM_SETFOCUS/KILLFOCUS` | 焦点链；IME 启用/禁用 |
| 拖放 | `IDropTarget` | OLE 拖放；文件/文本/自定义格式 |
| 剪贴板 | `OleGetClipboard` | 文本/图片/自定义格式 |

- 高频指针事件合并：同一帧内多次移动只保留最新位置，但保留按下/释放顺序。
- 触摸/笔的 `PointerId` 用于多指手势。
- 键盘布局变化（`WM_INPUTLANGCHANGE`）刷新键位映射与死键状态。
- M3-S3.5 现状：`WM_MOUSEMOVE` 首次到达时 `TrackMouseEvent(TME_LEAVE)`，`WM_MOUSELEAVE` 合成一条 `PointerAction::Leave`（带最后一次 DIP 位置），UI 层据此清除悬停；指针捕获由 UI 路由保持，离开窗口不会中断拖拽。鼠标按下（任意键）时窗口 `SetCapture`，最后一个按着的键松开后 `ReleaseCapture`：指针拖出客户区、甚至拖出窗口以后，`WM_MOUSEMOVE` 与 `WM_*BUTTONUP` 仍然送到窗口（坐标在客户区外为负或超出尺寸），松手在窗口外也能结束这次按下。捕获被系统收走时窗口收到 `WM_CAPTURECHANGED`：此时不再有抬起送来，窗口发一条 `PointerAction::Cancel`（带最后位置与修饰键），UI 层按取消结束这次按下。输入词汇来自基础模块 `jewel/core/input.hpp`，平台层翻译后直接就是 UI 层消费的类型。`WM_POINTER*` 统一、事件合并与死键仍待后续阶段。

### 4.5 IME（TSF）

```text
ITfThreadMgr / ITfDocumentMgr / ITfContext
  ├─ 组合开始/更新/结束
  ├─ 候选窗定位（屏幕坐标 → DIP → 光标矩形）
  ├─ 提交文本（UTF-16 → UTF-8）
  └─ 焦点丢失时提交或取消组合
```

- 优先 TSF；失败回退 IMM32（`ImmGetContext`/`ImmSetCompositionWindow`）。
- 组合文本在 `TextBox` 内以下划线/高亮显示；候选窗位置由控件提供 `CaretRect`。
- 中文/日文/韩文输入法专项测试；全角/半角、标点转换。
- 禁用 IME 的控件（密码框）通过 TSF 标志控制。

当前实现走 IMM32（TSF 留到 M7 的无障碍轮次），消息映射：

| 消息 | 处理 |
| --- | --- |
| `WM_IME_STARTCOMPOSITION` | 标记组合开始，抑制按键投递，并把控件最后报告的光标位置再送一次（输入法此时才读组合窗与候选窗位置） |
| `WM_IME_COMPOSITION` + `GCS_COMPSTR` | `ImmGetCompositionStringW` 取组合串 → `TextEvent{composition=true}`，控件就地显示（下划线、参与排版） |
| `WM_IME_COMPOSITION` + `GCS_RESULTSTR` | 取提交结果 → `TextEvent{composition=false}`；同一轮的 `WM_IME_CHAR` 不再转 `WM_CHAR`，否则同一段文本会被插两次 |
| `WM_IME_ENDCOMPOSITION` | 清掉组合串（Esc 取消时没有提交事件） |
| `WM_IME_SETCONTEXT` | 清掉 `ISC_SHOWUICOMPOSITIONWINDOW`：组合串由控件自己画，输入法不必再悬浮一个组合窗 |
| `WM_IME_REQUEST` + `IMR_QUERYCHARPOSITION` | 填 `IMECHARPOSITION`（屏幕坐标的光标左上角、行高、文档区）并返回 `TRUE`：TSF 输入法（微软拼音经 IMM32 兼容层）不认 `ImmSetCandidateWindow`，只信这个回答 |

- **输入窗跟随光标**：自绘光标意味着系统不知道光标在哪，因此控件必须报告。`Widget::reportImeCaret(Rect)` 像 `animationScheduler()` 一样沿父链把矩形换算到窗口坐标，`Window` 转发给 `IWindow::setImeCaretRect()`；Win32 侧用同一个矩形喂三条通道——**组合字体**（`ImmSetCompositionFont`，高度取光标行高，输入法据此算行高与基线）、**组合窗**（`COMPOSITIONFORM{CFS_FORCE_POSITION}`，客户区坐标，`CFS_FORCE_POSITION` 表示"别自己挪"）、**候选窗**（`CANDIDATEFORM{CFS_CANDIDATEPOS}`，屏幕坐标、光标下沿），外加 `IMR_QUERYCHARPOSITION` 的屏幕坐标回答。三条都要给：原生 IMM32 输入法（搜狗）看组合窗与组合字体，TSF 输入法（微软拼音）看字符位置请求，只给一条就会出现"一个准一个跑偏"。失焦或控件隐藏时报告空矩形。只累加平移，旋转/缩放的容器不参与定位。
- **框架不解释输入方式**：组合、候选、翻页都是输入法自己的事，框架只做两件——把提交后的文字送进控件、把组合串交给控件就地显示；输入法换成 TSF 或别的实现，这条链路不变。

### 4.6 主题与系统事件

- 系统主题：读取 `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme`；`WM_SETTINGCHANGE` 监听 `ImmersiveColorSet`。
- 强调色：读取 DWM/UISettings 的系统 accent color，供 `Theme::withAccent` 与 MD3 dynamic color 使用。
- 高对比度：`SystemParametersInfo(SPI_GETHIGHCONTRAST)`；切换时应用 `Theme::highContrast()`。
- 减弱动效：`SPI_GETCLIENTAREAANIMATION`；关闭时 `Theme::withMotionScale(0)`。
- 设计语言：平台只提供系统外观输入（主题/强调色/对比度/动效偏好）；MD3/Fluent2 的 token 解析在 `jewel_style_*` 内完成。
- 电源/会话：`WM_POWERBROADCAST`（挂起/恢复）、`WM_WTSSESSION_CHANGE`（锁屏）。
- 显示器变化：`WM_DISPLAYCHANGE`；刷新率/HDR 变化触发 swapchain 重建。

### 4.7 透明与 DWM 限制

- Vulkan `VK_KHR_win32_surface` 的 swapchain 通常以不透明方式合成；真正的逐像素透明窗口依赖 DirectComposition（DXGI swapchain），Vulkan 无法直接使用。
- 系统 Mica 需要窗口背景透出：优先使用支持 alpha 合成的交换链（`VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR`），驱动不支持时系统背景回退 `None`，内容可显式用 `AcrylicBrush` 模拟。
- 系统 backdrop 需要 `DwmExtendFrameIntoClientArea`（通常 `-1` 边距）扩展客户区，并让内容在背景区域输出 alpha；不透明 surface 会完全遮住 Mica/Acrylic。
- Mica/Acrylic 只影响窗口背后的合成，不模糊窗口内的 Vulkan 内容；内容内部需要模糊时使用 `AcrylicBrush`/`BlurBrush`。
- 方案：
  1. 系统 Mica/Acrylic（DWM backdrop）——推荐，零 GPU 成本。
  2. 客户区内亚克力（`AcrylicBrush`）——捕获背景 + 模糊（分册 03），不是系统窗口背景；窗口本身不透明。
  3. 透明窗口——仅在平台能力检测通过时启用（层级窗口回退，性能较低），否则回退方案 1/2。
- 文档与 API 明确 `WindowBackdrop::Transparent` 是尽力而为。
- `WindowBackdrop::Auto` 由当前设计语言解析：MD3 → `None`/纯色 surface，Fluent2 → `Mica`；平台层只负责执行解析结果。

### 4.8 无障碍（后续）

- UI Automation Provider：控件映射为 `IRawElementProviderSimple`/`IInvokeProvider`/`ITextProvider`。
- 键盘导航、焦点可视化、屏幕阅读器名称/角色/状态。
- 首版提供语义树与基础属性；完整 UIA 在 M7 之后。

---

## 5. 平台扩展指南

### 5.1 新增平台步骤

1. 实现 `IPlatform`、`IWindow`、输入/剪贴板/对话框/主题/显示器接口。
2. 实现表面创建：Vulkan 后端需要的 `createSurface`（或提供 `ISurfaceProvider` 的专用实现）。
3. 注册 CMake 目标 `jewel_platform_<name>`，由 `JEWEL_PLATFORM` 选择。
4. 映射输入事件到内部 `PointerEvent/KeyEvent/TextEvent/ImeEvent`。
5. 实现 DPI/缩放、主题、强调色、高对比度、显示器信息。
6. 通过平台一致性测试（窗口生命周期、输入、DPI、IME、关闭）。

### 5.2 Linux（预留）

- Wayland：`wl_surface` + `VK_KHR_wayland_surface`；X11：`VK_KHR_xlib_surface`。
- 输入：libinput/wayland 协议；IME：ibus/fcitx。
- DPI：`wl_output` scale；分数缩放需处理像素对齐。
- 文件对话框：portal。

### 5.3 macOS（预留）

- Cocoa `NSWindow`/`NSView`；Vulkan 通过 MoltenVK 或未来 Metal 后端。
- 输入：`NSEvent`；IME：`NSTextInputClient`。
- 坐标原点左下，需要统一到左上 DIP。
- 若走 Metal 后端，`IRenderDevice` 抽象需支持多后端（分册 03 的接口预留）。

---

## 6. 线程与同步细节

- `HWND` 创建/销毁/消息处理仅 UI 线程。
- `HWND` 创建/销毁/消息处理仅 UI 线程；`VkSurfaceKHR` 由渲染线程通过 `IWindow::createSurface` 创建并独占使用；窗口销毁时渲染线程先销毁表面并回传确认，UI 线程再销毁 `HWND`。
- 窗口尺寸变化：UI 线程收到 `WM_SIZE` → 立即更新逻辑尺寸并发布新 ViewportState → 通过无锁队列通知渲染线程重建 swapchain → 布局异步执行；UI 线程不等待 swapchain 或布局完成。
- 最小化：尺寸为 0，渲染线程跳过 acquire；恢复时用最新尺寸重建。
- 关闭：UI 线程发送关闭请求 → 渲染线程刷出最后一帧（可选）→ 销毁表面 → 销毁 HWND。
- 输入事件在 UI 线程转换，不进入渲染线程。

---

## 7. 验证标准

- [ ] 窗口创建/显示/隐藏/关闭/最小化/恢复无泄漏、无挂起。
- [ ] 窗口缩放立即更新视口；swapchain 重建与布局异步执行，UI 线程不等待。
- [ ] 五种 `WindowMode` 创建、拖拽/缩放/任务栏/owner 行为正确。
- [ ] DWM 边框画刷（仅 `SolidBrush`）在 Win11 生效、Win10 no-op；Mica/Acrylic/Tabbed 在 Win11 22H2+ 生效、Win10 回退。
- [ ] 100%/125%/150%/200% DPI 与跨显示器拖动布局正确。
- [ ] 中/日/韩 IME 组合、候选窗定位、提交/取消正确。
- [ ] 触摸/笔/鼠标统一事件模型，多指手势稳定。
- [ ] 系统强调色、高对比度、减弱动效、DPI 变化正确映射到 Theme。
- [ ] 自定义标题栏支持拖拽、双击最大化、Snap Layouts、系统菜单。
- [ ] 挂起/恢复、显示器热插拔、HDR 切换后渲染恢复。
- [ ] 平台实现不向公开头文件泄漏任何系统类型。
