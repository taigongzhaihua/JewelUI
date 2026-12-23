# JewelUI 设计文档（总览）

使用现有接口请从 [公开 API 使用手册](api/README.md) 开始。下文是设计草案，不代表所有接口均已实现。

| 项目 | 内容 |
| --- | --- |
| 名称 | JewelUI |
| 版本 | v0.12（设计草案） |
| 状态 | 待评审 |
| 日期 | 2026-12-01 |
| 语言标准 | C++20（框架与使用者代码均要求 C++20 及以上） |
| 首个平台 | Windows 10/11（x64 / arm64） |
| 渲染后端 | Vulkan 1.3（最低 1.2，特性分层降级） |
| 默认外观 | Jewel Everyday（`JEWEL_DESIGN=everyday`，保留 `md3` 备选，可编译前替换为 Fluent2/fd2/自定义） |
| 文档入口 | 本文件；分册见文末[文档索引](#12-文档索引) |

---

## 1. 项目定位

JewelUI 是一个**声明式、面向对象、GPU 驱动**的 C++20 桌面 UI 框架。

它把"界面"统一抽象为**控件树（Widget Tree）**：窗口、页面、布局、容器、文本、按钮、装饰器全部是控件；控件由**声明式元素（Element）**描述，由框架内部完成实例化、布局、绘制、命中测试、动画与合成。所有可见内容的着色统一走**画刷（Brush）**，所有几何绘制统一走**有符号距离场（SDF）**，因此天然获得高质量抗锯齿、可编程圆角、矢量路径、布尔几何与模糊/亚克力等效果。

目标不是做一个"能用"的 UI 库，而是做一个**可长期演进、性能可度量、边界清晰**的框架：

- 使用者只写业务与界面描述，不接触 Vulkan、FreeType、HarfBuzz、Win32 句柄。
- 框架内部把第三方依赖完全封装，公开头文件只出现 C++ 标准库与 JewelUI 自身类型。
- `main` 永远只有一行 `return jewel::Application::run<MyApp>(argc, argv);`。

### 1.1 设计目标

| 编号 | 目标 | 说明 |
| --- | --- | --- |
| G1 | 声明式 UI | 结构、样式、状态以声明方式描述，框架负责差量更新 |
| G2 | 统一着色 | 公开 API 只接受 `Brush`，不暴露颜色/纹理/着色器细节 |
| G3 | SDF 渲染 | 形状、路径、描边、圆角、文本覆盖均以 SDF/覆盖场抗锯齿 |
| G4 | 高性能 | 多线程录制、实例化批处理、绑定无关纹理、动画零重建 |
| G5 | 线程安全 | UI 线程与渲染线程分离，跨线程只传不可变快照 |
| G6 | 可扩展 | 平台层、渲染后端、文本后端均有抽象接口 |
| G7 | 零泄漏依赖 | 公开头文件不出现任何第三方头文件 |
| G8 | 极致 OOP | 一切可见皆对象；生命周期由框架托管 |
| G9 | 数据直通 | 属性/集合变更自动同步到界面，支持双向绑定与异步数据 |
| G10 | 可验证 | Golden Image、性能基准、模糊测试、CI 门禁 |
| G11 | 外观可替换 | 默认 MD3；编译前可切换 Fluent2（fd2）/自定义设计语言包 |
| G12 | 控件可定制 | 用户可替换控件模板、附加行为、子类化或自定义控件 |
| G13 | 描边完整 | 支持实线/虚线、端点/连接、四边独立虚线、SVG dash 映射 |
| G14 | 图形变换 | 平移、拉伸、旋转、斜切、镜像；渲染变换与布局变换分离 |
| G15 | 字体族与回退 | 首选 `FontFamily` + 有序回退链；按 run 回退；装饰线完整 |
| G16 | 命令行启动 | `main(argc, argv)` 透传；`run` 参数默认值；内置 help/version 与应用扩展 |
| G17 | 窗口形态完整 | Normal/TitleBarless/Borderless/Popup/ToolWindow；DWM 边框画刷（仅 SolidBrush）与 Mica/Acrylic 背景 |
| G18 | 任意形状裁剪 | 矩形/圆角矩形/圆/椭圆/路径/布尔结果均可作为裁剪区域；AA 与命中一致 |
| G19 | 任意图形命中 | 任意 `Shape` 的填充/描边/边框/布尔结果/路径/裁剪均精确命中；与绘制共用几何 |
| G20 | 缩放即时、布局异步 | Viewport 先更新；布局在不可变快照上异步计算；UI 线程不全量重排、不被 resize 阻塞 |

### 1.2 非目标（首版）

- 不做 Web/移动端渲染（但平台抽象预留）。
- 不做 3D 场景（SDF 2D 合成器，未来可在同一 Vulkan 设备上扩展）。
- 不内置脚本引擎（C++ 即界面语言）。
- 不承诺跨编译器二进制 ABI 兼容（推荐静态链接；见分册 07）。
- 不做完整的 CSS 引擎；SVG 仅覆盖静态图形子集（见分册 02）。

---

## 2. 设计原则

1. **描述与执行分离**：`Element` 只描述"是什么"，`Widget` 才是"运行中的对象"。
2. **不可变跨线程**：跨线程传递的元素树、显示列表、场景快照全部不可变，杜绝数据竞争。
3. **线程归属明确**：每个对象有 `Dispatcher` 归属，调试期强制校验，发布期零开销。
4. **一次描述，多处复用**：同一 `Element` 可在多窗口/多页面复用；状态在 ViewModel 或控件内部。
5. **GPU 优先但不失控**：能用实例化/绑定无关解决的，绝不增加 draw call；能用 uniform 动画的，绝不重建几何。
6. **公开面最小化**：公开头文件只暴露值语义句柄 + 稳定抽象；实现细节全部 PIMPL。
7. **性能预算驱动**：每个里程碑都带帧时间、内存、draw call 指标，回归即失败。
8. **可替换**：Vulkan 是首个后端而非唯一后端；Win32 是首个平台而非唯一平台。
9. **默认安全**：空句柄、跨线程访问、资源失效均有明确行为，不 UB。
10. **可诊断**：内置帧统计、GPU 标记、对象计数、绑定泄漏检测。
11. **外观与逻辑分离**：控件逻辑稳定；外观由可替换的设计语言包、模板与运行时主题提供，控件不得硬编码视觉常量。
12. **可扩展而非可篡改**：用户通过公开的模板/行为 API 定制控件，不依赖内部实现；扩展与核心共享同一生命周期、线程与无障碍规则。

---

## 3. 总体架构

### 3.1 分层

```text
┌──────────────────────────────────────────────────────────────┐
│ 使用者代码（C++20）                                           │
│   main(argc, argv) → Application::run<App>(argc, argv)          │
│   Element 声明 / ViewModel / 动画 / 状态机                     │
├──────────────────────────────────────────────────────────────┤
│ 公开 API（include/jewel/**，零第三方头文件）                   │
├──────────────────────────────────────────────────────────────┤
│ UI 框架层                                                     │
│   Element / Widget / 布局 / 控件库 / 样式主题                   │
│   Design Language（MD3 默认 / Fluent2 / 自定义，编译期）         │
│   ControlTemplate / TemplateBinding / Behavior（用户扩展）       │
│   Property / Binding / StateMachine / Animation               │
├──────────────────────────────────────────────────────────────┤
│ 图形与文本层                                                   │
│   Shape(SDF) / Path / 布尔几何 / Brush / SVG / 命中测试         │
│   FreeType + HarfBuzz 文本栈（内部）                           │
├──────────────────────────────────────────────────────────────┤
│ 场景与合成层                                                   │
│   DisplayList / SceneSnapshot / Layer / Backdrop / 动画通道     │
├──────────────────────────────────────────────────────────────┤
│ 渲染层（内部）                                                 │
│   Vulkan Device / Swapchain / Batch / Atlas / Pipeline Cache   │
│   渲染线程 + 并行命令录制                                       │
├──────────────────────────────────────────────────────────────┤
│ 平台层（内部，可扩展）                                         │
│   Win32: 窗口 / DPI / 输入 / IME / DWM / 剪贴板 / 拖放          │
├──────────────────────────────────────────────────────────────┤
│ 第三方（静态链接，仅内部可见）                                  │
│   Vulkan Loader / FreeType / HarfBuzz / zlib / VMA 等           │
└──────────────────────────────────────────────────────────────┘
```

### 3.2 运行时对象全景

```text
Application（应用实体，不是窗口）
├── Platform            Win32 实现，可替换
├── Dispatcher          UI 线程消息循环与任务队列
├── FrameClock          vsync 对齐的帧时钟
├── ServiceHost         后台服务容器（生命周期管理）
├── ResourceManager     字体 / 图片 / SVG / 主题 / 字符串
├── ThemeManager        设计语言包（编译期）→ Theme 快照（运行时）
├── WindowManager       Window 注册表（Window.show 自行创建/呈现）
│   └── Window（控件）→ Page → 控件树
├── RenderEngine        渲染线程、Vulkan 设备、每窗口 Swapchain
└── Diagnostics         帧统计 / GPU 标记 / 对象计数
```

### 3.3 帧流水线

```text
OS 输入 ──► UI Dispatcher（UI 线程）
              │ 1. 输入分发 / 焦点 / 手势
              │ 2. 绑定更新 / UI 侧动画采样
              │ 3. Build + Reconcile（差量）
              │ 4. Measure / Arrange
              │ 5. Paint → DisplayList（不可变）
              ▼
        SceneSnapshot（三缓冲，无锁交换）
              ▼
        渲染线程 + 录制工作线程
              │ 6. 实例数据 / uniform 上传
              │ 7. 排序、合批、裁剪合并
              │ 8. 并行录制次级命令缓冲
              │ 9. 提交、呈现、帧反馈
              ▼
            GPU / DWM
```

### 3.4 数据通路

```text
后台线程 / 服务
   │ Property<T> / ObservableCollection<T> 变更
   ▼
Dispatcher 队列（线程安全入队，合并同帧多次变更）
   ▼
绑定引擎（UI 线程）
   ├─ 细粒度：直接写控件属性 → 局部失效（不重建结构）
   └─ 结构级：标记脏子树 → Build/Reconcile
   ▼
Layout → Paint → SceneSnapshot → Render
```

---

## 4. 模块划分与目录

```text
JewelUI/
├─ CMakeLists.txt
├─ CMakePresets.json
├─ cmake/                         # 编译选项、依赖封装、GC 配置
├─ include/jewel/                 # 唯一公开头文件根
│  ├─ jewel.hpp                   # 总入口
│  ├─ core/                       # Object/Ref/Property/Dispatcher/Task
│  ├─ ui/                         # Application/Window/Element/Widget/Controls
│  │  ├─ templates/               # ControlTemplate/TemplateBinding/PropertyDescriptor
│  │  └─ behaviors/               # Behavior/BehaviorHandle
│  ├─ style/                      # DesignPack/Theme/tokens（MD3/Fluent2/自定义）
│  ├─ graphics/                   # Color/Brush/Shape/Path/Svg/Bitmap
│  ├─ animation/                  # Timeline/Easing/Parallel/Sequence
│  └─ text/                       # Font/TextLayout/TextMetrics
├─ src/
│  ├─ core/                       # 属性系统、调度器、协程
│  ├─ ui/                         # 元素、控件、布局、样式、输入
│  │  ├─ templates/               # 模板实例化与部件契约
│  │  └─ behaviors/               # 附加行为
│  ├─ style/                      # MD3 / Fluent2 / 自定义设计语言包
│  ├─ graphics/                   # SDF、布尔几何、SVG、路径缓存
│  ├─ text/                       # FreeType/HarfBuzz 封装
│  ├─ render/
│  │  ├─ api/                     # 后端抽象（IRenderDevice 等）
│  │  └─ vulkan/                  # Vulkan 实现
│  ├─ platform/
│  │  ├─ api/                     # IPlatform/IWindow/IInputSink
│  │  └─ win32/                   # Win32 实现
│  └─ detail/                     # 私有头文件（第三方类型可出现）
├─ third_party/
│  ├─ freetype/                   # 源码引入、固定版本
│  ├─ harfbuzz/                   # 源码引入、固定版本
│  ├─ vulkan/                     # 头文件 + 内部加载器
│  └─ ...                         # zlib、VMA 等
├─ shaders/                       # HLSL 源 + 预编译 SPIR-V
├─ tests/
│  ├─ unit/                       # 几何/布局/绑定/动画
│  ├─ golden/                     # 离屏渲染对比
│  └─ perf/                       # 帧时间与内存基准
├─ samples/
└─ docs/
```

命名约定：

- 命名空间根为 `jewel`，子命名空间 `core`、`ui`、`style`、`graphics`、`animation`、`text`。
- 公开类型 PascalCase，成员/方法 camelCase（如 `fontSize`、`onClick`）。
- 公开头文件扩展名 `.hpp`，内部实现 `.cpp` / `.h`（`src/detail`）。
- 宏仅保留 `JEWEL_API`、`JEWEL_VERSION_*`、`JEWEL_DIAGNOSTIC_*`。

---

## 5. 关键设计决策

| 决策 | 备选 | 选择与理由 |
| --- | --- | --- |
| 声明式模型 | 立即模式 / 纯保留模式 | **保留树 + 元素差量**：兼顾声明式写法、命中测试、动画连续性与无障碍；立即模式无法自然承载每控件状态机 |
| 形状渲染 | 三角剖分 + MSAA / 纯分析覆盖 | **SDF 统一着色**：天然 AA、圆角/描边/布尔运算统一、可 uniform 动画；复杂路径用缓存 SDF 纹理补足 |
| 裁剪 | 仅矩形/圆角矩形 / 任意 `Shape` | **任意 `Shape` 裁剪**：复用 Box/Ellipse/Polygon/Path/GroupShape；嵌套求交、Exclude 挖洞；SDF/mask 分层回退 |
| 命中测试 | 仅 AABB / 几何精确 | **几何精确 + BVH**：任意 `Shape` 填充、描边/虚线、边框、布尔结果与 `Clip` 共用几何缓存；不依赖 SDF 纹理分辨率 |
| SDF 生成位置 | 全部 GPU 生成 / 全部 CPU 生成 | **解析 SDF 在 GPU；路径 SDF 默认 CPU 异步烘焙 + 图集缓存；GPU compute 作为大尺寸/动态路径的可选加速**，两者输出同编码、渲染端无差异 |
| 文本 | LCD 次像素 / 灰度 / SDF | **灰度覆盖 + 可选 SDF 图集**：跨 DPI/HDR 一致，旋转缩放不失真；原生字号优先灰度保证锐度 |
| 画刷表示 | 每类画刷独立虚基类 | **统一值语义 `Brush` 句柄**：API 单一入口，后端按材质类型特化管线，未来可加画刷而不破 API |
| 对象生命周期 | `shared_ptr` 公开 | **内部侵入式引用计数 + 公开轻量句柄**：无循环引用泄漏、无 ABI 暴露、跨线程安全 |
| 线程模型 | 每窗口一线程 / 单 UI 线程 | **单 UI 线程 + 渲染线程 + 工作池**：输入/可变状态/绑定天然串行，跨线程仅传不可变快照；布局在快照上异步 |
| 布局执行 | 全量 UI 线程同步重排 / 异步快照布局 | **Viewport 即时 + 布局异步**：UI 线程发布 `LayoutSnapshot`，Compute lane 计算 `LayoutResult`，UI 原子提交最新 epoch；旧场景用 `resizeTransform` 过渡 |
| 动画执行 | 全部 UI 线程 | **双通道**：合成器通道（变换/透明度/SDF 参数）在渲染线程采样；布局相关属性在 UI 线程采样 |
| 外观风格 | 运行时换肤 / 编译期包 | **编译期设计语言包 + 运行时 Theme**：默认 MD3，可换 Fluent2/自定义；未选中包被裁剪，主题仍可运行时切换 |
| 控件定制 | 仅继承 / 模板 + 行为 | **模板与行为分离**：外观用 `ControlTemplate`/token，行为用 `Behavior`/子类/自定义控件；公开扩展 API、无内部依赖 |
| 窗口呈现 | 由 Application 打开 / 由 Window 自呈现 | **窗口自身呈现**：`Window.show()`/`showDialogAsync()` 创建原生窗口与 Swapchain；Application 只注册、跟踪与退出管理 |
| 窗口形态 | 单一窗口样式 / 模式化 | **WindowMode + DWM 能力查询**：Normal/TitleBarless/Borderless/Popup/ToolWindow；边框仍走 `Brush`，DWM 仅接受 `SolidBrush`；Mica/Acrylic 按 Win11 能力回退 |
| 动画目标 | 每属性结构体 / `PropertyDescriptor` + 通道 | **类型安全目标**：`card[Widget::Opacity]` 返回 `PropertyTarget<float>`；画刷用 `BrushTarget` 子通道；无 `Opacity{}` 伪结构体 |
| Vulkan 特性 | 最低公版 | **特性分层**：基线（1.0 能力）+ 增强（1.3 动态渲染/bindless/时间线信号量），按设备降级 |
| 依赖交付 | 动态库 / 包管理 | **静态库 + 源码 vendoring**：部署简单、可 LTO/函数级裁剪；开发工具可用包管理器 |

---

## 6. 需求可追溯性

| # | 需求 | 落点 | 分册 |
| --- | --- | --- | --- |
| 1 | 使用者至少 C++20 | 公开头文件语言级别断言（`__cplusplus`，MSVC 取 `_MSVC_LANG`）；CMake `cxx_std_20` | 07 |
| 2 | 框架 C++20 编写 | 全代码基线；协程、`std::jthread`、`concepts`、`span` | 01/07 |
| 3 | 首支持 Windows，预留多平台 | `IPlatform`/`IWindow`/`ISurface` 抽象；Win32 独立模块 | 06 |
| 4 | Vulkan + 多线程渲染 + 批处理 | 渲染线程、并行次级命令缓冲、实例化合批、bindless | 03 |
| 5 | 全部 SDF 渲染、天然 AA | 解析 SDF + 路径 SDF 缓存 + 字形覆盖场 | 02/03 |
| 6 | 公开着色统一 Brush | `Brush` 值句柄；纯色/线性/径向/贴图/模糊/亚克力 | 02/03 |
| 7 | 四边四角不一致、矢量路径、SVG、布尔、命中测试 | `BoxShape` 四角半径/四边内缩/四边独立描边；`Path`；自研 SVG；平面布尔；几何/SDF 命中 | 02 |
| 8 | 一切所见均为对象、极致 OOP | `Object` 根、`Widget` 树、框架托管生命周期 | 01/05 |
| 9 | FreeType + HarfBuzz、灰度表 | 源码静态库、HarfBuzz 整形、FT 灰度光栅 + SDF 图集 | 04 |
| 10 | UI-数据自动传输更新 | `Property`/`ObservableCollection`/`Binding`/Dispatcher 合并 | 01 |
| 11 | 声明式 UI，一切皆控件 | Element/Widget 统一模型；Window/Page/Layout 均为控件 | 05 |
| 12 | 状态机 + 动画（并行/串行组） | `StateMachine`、`PropertyTarget`/`tween`/`keyframes`、`AnimationHandle`（play/pause/stop/reverse/seek/repeat） | 05/09 |
| 13 | Application 是应用实体 | Application 持有窗口注册表、服务、渲染器、调度器；Window.show()/showDialogAsync() 自行呈现 | 05 |
| 14 | UI/渲染线程分离、异步、线程安全 | Dispatcher、不可变快照、SPSC、`Task<T>`、取消 | 01/03 |
| 15 | main 极简 | `Application::run<TApp>(argc, argv)` 一行；argc/argv 有默认值 | 05 |
| 16 | 第三方零泄漏 | PIMPL、内部头、头文件卫生 CI | 07 |
| 17 | FT/HB 源码引入、正式版静态库、函数级裁剪 | vendoring、模块裁剪、LTO、`/Gy`、`--gc-sections` | 04/07 |
| 18 | 外观默认 Everyday，保留 MD3，可编译前替换（如 fd2） | `DesignPack`/`Theme`/外观属性 三层；`JEWEL_DESIGN` CMake 选项；控件零硬编码 | 08 |
| 19 | 用户可自定义控件外观与行为 | `ControlTemplate`/`TemplateBinding`/`PropertyDescriptor`；`Behavior`；子类化/自定义控件 | 09 |
| 20 | 支持虚线描边 | `DashStyle`；`Path::dashed`；SDF 缓存/着色器弧长快速路径；SVG dash 映射 | 02/03 |
| 21 | 图形变换（拉伸/旋转/镜像/平移等） | `Transform2D`/`TransformOrigin`/`StrokeScaling`；渲染变换 vs 布局变换；镜像绕数处理 | 02/03/05 |
| 22 | 字体族设置与字体回退 | `FontFamily`/`FontFamilyList`/`Font` 回退链；按 run 覆盖切分；装饰线 | 04 |
| 23 | 命令行参数启动 | `run(argc, argv, options)` 默认参数；`CommandLine`/`onConfigure`；help/version | 05/06 |
| 24 | 窗口模式、边框画刷、Mica/Acrylic 背景 | 公开 `borderBrush: Brush`（仅 SolidBrush）；DWM 单色；`WindowMode`/`WindowBackdrop`/`WindowCapabilities`；Win11 能力回退 | 05/06 |
| 25 | 任意图形裁剪 | `Clip` 复用任意 `Shape`（矩形/圆角矩形/圆/椭圆/路径/布尔结果）；SDF/mask 回退；AA 与命中一致 | 02/03/05 |
| 26 | 任意图形命中测试 | `Widget::hitTest`/`HitTestOptions`；任意 Shape 填充/描边/边框/布尔/路径；`hitTestShape`/`hitTestCore`；BVH；裁剪/变换/容差 | 02/05 |
| 27 | 窗口缩放与异步布局 | Viewport 立即发布；`LayoutSnapshot`/`LayoutResult` + epoch；Compute lane 布局；`resizeTransform`；UI 不全量重排 | 01/03/05/09 |

---

## 7. 性能预算

目标：4K（3840×2160）@120Hz，典型设置页/列表/对话框混合界面。

| 阶段 | 预算（每帧） | 说明 |
| --- | --- | --- |
| 输入 + 绑定 | ≤ 0.4 ms | 变更合并，避免重复构建 |
| Build + Reconcile | ≤ 0.8 ms | 结构不变时零构建 |
| Layout | ≤ 0.8 ms（worker） | 布局缓存命中率 > 95%；UI 线程只提交结果，提交 ≤ 0.2 ms |
| Paint / DisplayList | ≤ 1.0 ms | 显示列表按版本缓存 |
| 场景构建 + 合批 | ≤ 1.2 ms | 实例写入环形缓冲 |
| 命令录制（并行） | ≤ 1.5 ms | 4 工作线程 |
| GPU | ≤ 4.0 ms | 含 1 层亚克力背景模糊 |
| 呈现余量 | ≥ 1.5 ms | 120Hz 总预算 8.33 ms |

其他指标：

- 单帧 draw call：静态界面 ≤ 32；复杂界面 ≤ 64。
- 10,000 字形 + 2,000 SDF 形状 @ 4K ≥ 120fps（目标 GPU）。
- 空闲帧 CPU ≤ 0.5 ms（无动画、无输入时降帧）。
- 窗口 resize：UI 线程只做尺寸/视口更新与布局快照提交，目标 ≤ 0.2 ms；全量布局在 worker，swapchain 重建在渲染线程。
- 内存：字形图集默认上限 64 MB，图片缓存默认 256 MB，路径 SDF 缓存默认 64 MB，均可配置。
- 首帧启动：示例应用 ≤ 300 ms（不含字体首次扫描）。
- 设计语言：编译期选择，运行时零分支；未选中的风格包不进入二进制。
- 控件定制：无模板/行为覆盖时零额外开销；模板绑定只更新目标，不重建模板树。

---

## 8. 里程碑

| 里程碑 | 内容 | 验收标准 |
| --- | --- | --- |
| M0 骨架 | CMake、Application、`run(argc, argv)`、help/version、Win32 窗口模式、Vulkan 清屏、日志/断言 | `main` 一行启动，`--help` 可用，窗口可缩放，验证层零错误 |
| M1 SDF 基元 | `BoxShape` 四角/四边、圆/椭圆、`SolidBrush`/`LinearGradientBrush`/`RadialGradientBrush`、AA、平移/拉伸/旋转/镜像 | 4K 下边缘无锯齿，圆角连续可动画；变换后命中一致 |
| M2 文本 | FT/HB 静态库、整形、灰度图集、字族/回退链、文本布局、装饰线 | 中英混排、CJK/emoji 回退、选择/命中、装饰线正确 |
| M3 声明式 UI | Element/Widget/Reconcile、Column/Row/Grid/Stack、基础控件、绑定、默认 MD3 | 计数器示例 < 100 行；属性更新不重建；MD3 token/模板生效 |
| M3.5 风格包 | Fluent2（fd2）风格包、`JEWEL_DESIGN` 切换、自定义包接口 | 同一示例切换 md3/fd2 无需改业务代码 |
| M3.6 控件定制 | `ControlTemplate`/`TemplateBinding`/`TemplateRegistry`、`Behavior`、自定义控件示例 | 用户不改框架源码即可换 Button 模板、附加拖拽行为 |
| M4 矢量 | Path、布尔运算、自研 SVG、路径 SDF 缓存（CPU 烘焙；GPU compute 可选）、描边（实线/虚线）、任意 Shape 裁剪、任意图形命中 | SVG 图标保真；布尔结果可命中；虚线 pattern/offset 正确；路径/布尔裁剪与 AA 正确；填充/描边命中一致 |
| M5 效果与动画 | 图层、模糊、亚克力、状态机、并行/串行动画 | 亚克力窗口 60fps；动画无每帧分配 |
| M6 多线程与多窗口 | 并行录制、多窗口、异步布局/缩放、窗口模式/边框/Mica 回退、服务、异步数据 | 4 窗口共享设备；五种窗口模式可创建；resize 不阻塞 UI；Win10 回退正确；线程检查零告警 |
| M7 打磨 | IME/无障碍、主题、文档、性能门禁 | 通过全部 Golden/Perf/模糊测试 |

---

## 9. 风险与对策

| 风险 | 影响 | 对策 |
| --- | --- | --- |
| 路径布尔运算数值鲁棒性 | 几何错误、崩溃 | 定点网格 + 扫描线 + 随机模糊测试；失败回退到 SDF CSG |
| 路径 SDF 纹理内存/质量 | 大路径模糊、显存膨胀 | 分块 SDF、LOD 重缓存、超大路径走解析/分块策略 |
| CPU SDF 烘焙首帧/大文档尖峰 | 首帧卡顿、交互掉帧 | 工作池 + 每帧预算 + 异步占位；大/动态路径可选 GPU compute；LOD/缓存 |
| 复杂裁剪的片元成本/遮罩带宽 | 复杂界面掉帧、显存上升 | 默认 8 个 SDF 裁剪上限；复杂布尔/多层转 R8 mask；clip 几何缓存；批处理与降级 |
| 复杂路径/布尔命中成本 | 高频鼠标移动掉帧 | 曲线 BVH + 布尔结果缓存；按需启用并行命中；避免逐像素采样 |
| 异步布局结果过期/撕裂 | 视觉与命中错位 | layout epoch + 最新结果提交；旧场景 `resizeTransform` 同时用于渲染与命中；属性/DPI 变化递增 epoch |
| 自定义控件无法快照化 | 异步布局退化为 UI 线程 | 提供纯布局节点 API；不支持时整窗回退 UI 时间片布局，仍不做一次性全量重排 |
| Vulkan 驱动差异 | 花屏、崩溃 | 特性分层、能力探测、验证层 CI、设备矩阵测试 |
| DWM 透明/亚克力限制 | 真透明窗口不可用 | 系统 Mica/Acrylic + 客户区内背景捕获；文档明确限制 |
| IME/TSF 复杂度 | 中文输入异常 | 平台层隔离、CJK 专项测试、候选窗定位走 SDF 布局 |
| 文本质量调优 | 小字号发虚 | 原生字号灰度 + 轻度 hinting + 4 档次像素定位 |
| 设计 token 漂移/硬编码 | 风格切换不彻底 | 语义 token、控件零硬编码 lint、每包 Golden 与对比度测试 |
| 风格包模板分叉 | 维护成本高 | 模板共享部件与行为、仅覆盖差异；MD3 作为参考实现 |
| 模板/行为 API 膨胀或破坏 | 用户升级困难 | 扩展 API 版本化；模板/行为只依赖公开类型；每版本回归模板/行为测试 |
| 行为冲突/生命周期泄漏 | 交互异常、崩溃 | 行为由控件拥有、自动分离；顺序/优先级明确；调试期循环引用检测 |
| 并行布局复杂度 | 数据竞争、收益低 | 异步布局只在不可变 `LayoutSnapshot` 上执行；首版单 worker 串行；UI-affinity 控件整窗回退时间片布局 |
| 公开 ABI 不稳定 | 下游升级困难 | 推荐静态链接；共享库模式仅保证同编译器版本 |
| 编译时间膨胀 | 开发效率下降 | PIMPL、内部预编译头、可选 unity build、模块化 CMake 目标 |

---

## 10. 开放问题

1. 共享库交付是否需要稳定 C++ ABI（决定是否引入 C 接口层）？
2. 是否需要内置图标字体/默认主题字体（涉及授权）？
3. SVG 是否需要支持 `<text>` 与 CSS 选择器（首版可裁剪）？
4. 是否提供可视化调试器（控件树/绘制批次/绑定图）作为独立工具？
5. 动画是否需要物理弹簧的完整参数体系（刚度/阻尼/初速度）？
6. 多窗口是否支持每窗口独立 UI 线程（首版单 UI 线程）？
7. MD3 dynamic color 是否首版内置，还是仅从系统强调色派生？
8. 是否随框架提供开源图标集（如 Material Symbols），还是只定义 IconStyle token？
9. 多风格包构建（运行时选择）是否作为正式特性？
10. 模板是否需要类 XAML 的字符串语法，还是保持 C++ 函数式模板？
11. 行为/模板是否允许插件 DLL 热加载？若允许，ABI 与安全模型如何定义？
12. GPU SDF 加速的启用阈值（单路径分辨率/每帧未命中路径数/设备算力）如何设定？
13. 自定义控件的 `LayoutNode` 纯快照 API 如何设计，才能兼顾现有 `measure`/`arrange` 与异步布局？

---

## 11. 术语表

| 术语 | 含义 |
| --- | --- |
| Element | 不可变的声明式 UI 描述节点 |
| Widget | 由 Element 实例化出的保留对象，参与布局/绘制/命中 |
| DisplayList | 控件绘制输出的不可变绘制指令序列 |
| SceneSnapshot | 跨线程传递的完整帧场景（图层、绘制项、动画通道） |
| SDF | 有符号距离场，`<0` 在形状内，值等于到边界的最短距离 |
| Brush | 统一着色描述（纯色/渐变/贴图/模糊/亚克力） |
| 合批（Batching） | 将相同管线/材质的绘制项合并为一次实例化绘制 |
| Bindless | 通过描述符索引在着色器中动态访问纹理，减少绑定切换 |
| 合成器通道 | 渲染线程可独立采样的动画属性（变换/透明度/SDF 参数） |
| Reconcile | 对比新旧 Element 树并最小化更新 Widget 树的过程 |
| UBA | Unicode 双向算法（Unicode Bidirectional Algorithm） |
| DesignPack | 编译期选择的外观风格包（MD3/Fluent2/自定义） |
| Token | 语义化视觉常量（颜色角色、字号、圆角、elevation、动效） |
| Everyday | Jewel Everyday，面向 PC 的默认设计语言 |
| MD3 | Material Design 3，备选设计语言 |
| Fluent 2 / fd2 | Windows Fluent Design 2 风格包 |
| State Layer | 交互状态叠加的半透明颜色层（MD3） |
| 外观属性 | 单个控件的显式外观覆盖，优先级高于默认值与 token |
| ControlTemplate | 用户/设计语言提供的控件视觉树模板 |
| TemplateBinding | 模板内对控件属性的响应式绑定 |
| TemplatePart | 模板向控件暴露的具名部件（PART_*） |
| Behavior | 可附加到控件、扩展交互逻辑的生命周期对象 |
| DashStyle | 虚线 on/off pattern、相位、闭合对齐规则 |
| Transform2D | 2D 仿射变换（平移/缩放/旋转/斜切/镜像） |
| 渲染变换 | 只影响视觉、不影响布局的变换 |
| 布局变换 | 参与测量/排列的变换 |
| FontFamily | 字体族句柄（名称/文件/泛型族） |
| FontFamilyList | 首选字族 + 有序回退链 |
| 字体回退 | 按 run 覆盖选择候选字族的机制 |
| TextDecoration | 下划线/上划线/删除线装饰 |
| CommandLine | 解析后的命令行参数（选项/值/位置参数） |
| onConfigure | Application 启动前的命令行/选项钩子 |
| PropertyTarget | 动画/绑定的类型安全属性目标 |
| BrushTarget | 画刷子通道的动画目标（transform/stop/opacity 等） |
| AnimationHandle | 动画播放控制句柄（播放/暂停/停止/反向/跳转/循环） |
| Repeat | 动画重复策略（一次/次数/无限） |
| WindowMode | 窗口形态（Normal/TitleBarless/Borderless/Popup/ToolWindow） |
| WindowBackdrop | 窗口背景（Auto/None/Mica/Acrylic/Tabbed/Transparent） |
| WindowCornerPreference | 系统窗口圆角偏好（Win11；Win10 忽略） |
| WindowCapabilities | 平台窗口能力查询（边框画刷/Mica/分层等） |
| Clip | 任意 `Shape` 裁剪区域（Intersect/Exclude、AA） |
| HitTestOptions | 命中测试选项（填充/描边/边框/容差/裁剪/alpha） |
| LayoutSnapshot | UI 线程生成的不可变布局输入（worker 只读） |
| LayoutResult | 异步布局输出（按 epoch 提交，过期丢弃） |
| ViewportState | 窗口客户区/DPI/代数；resize 时先于布局更新 |

---

## 12. 文档索引

| 分册 | 内容 |
| --- | --- |
| [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md) | 分阶段开发计划、步骤/文件/类/验收与首批任务 |
| [COMMENT_STYLE.md](COMMENT_STYLE.md) | 注释规范：公开 API、内部接口、内部实现三层标准与检查工具 |
| [01-foundation.md](design/01-foundation.md) | 对象模型、属性/绑定、调度器、线程模型、异步、数据通路 |
| [02-graphics.md](design/02-graphics.md) | 颜色、画刷、SDF、形状、路径、布尔几何、任意 Shape 裁剪、SVG、命中测试 |
| [03-renderer.md](design/03-renderer.md) | Vulkan 渲染器、合批、多线程录制、效果、合成、资源管理 |
| [04-text.md](design/04-text.md) | FreeType/HarfBuzz、整形、字形图集、文本布局与命中 |
| [05-ui.md](design/05-ui.md) | 声明式 UI、布局、控件、样式、状态机、动画、Application/Window |
| [06-platform.md](design/06-platform.md) | 平台抽象、Win32 实现、DPI、输入、IME、DWM、扩展指南 |
| [07-build-deps.md](design/07-build-deps.md) | 第三方封装、构建系统、裁剪、测试、CI、ABI 与版本策略 |
| [08-design-language.md](design/08-design-language.md) | MD3 默认、Fluent2/fd2、编译期风格替换、token 与模板契约 |
| [09-customization.md](design/09-customization.md) | 用户自定义控件外观（ControlTemplate/TemplateBinding）与行为（Behavior/子类化） |
| [10-jewel-everyday.md](design/10-jewel-everyday.md) | Jewel Everyday 默认外观设计规范：令牌、控件状态、动效及验收；已实现为默认 `everyday` 设计包 |

---

## 13. 评审检查清单

- [ ] 27 条需求均有明确落点与验收方式（见第 6 节）。
- [ ] 公开 API 不出现 Vulkan/FreeType/HarfBuzz/Win32 类型（见分册 07）。
- [ ] 线程边界与所有权在类图中无歧义（见分册 01/03）。
- [ ] 每个性能预算都有对应基准用例（见分册 07）。
- [ ] 所有效果（模糊/亚克力）有降级路径（见分册 03）。
- [ ] 文本、SVG、布尔几何均有独立测试策略（见分册 02/04/07）。
- [ ] 默认 MD3 与至少一个替代风格（fd2）可通过编译切换，业务代码不变（见分册 08）。
- [ ] 控件源码无硬编码颜色/圆角/字体/动效时长（见分册 08）。
- [ ] 用户可在不改框架源码的情况下替换标准控件模板、附加行为、编写自定义控件（见分册 09）。
- [ ] 虚线描边在路径、四边边框、SVG 与动画 offset 下正确（见分册 02/03）。
- [ ] 平移/拉伸/旋转/斜切/镜像在 SDF、描边、文本、图像、命中与动画下一致（见分册 02/03/05）。
- [ ] 首选字族、回退链、按 run 回退、CJK/emoji 与装饰线正确（见分册 04）。
- [ ] 动画目标为 `PropertyTarget`/`BrushTarget` 子通道，Brush 流动光效可循环且不重建控件（见分册 05）。
- [ ] 动画支持启动/暂停/停止/取消/完成/反向/跳转/有限与无限循环（见分册 05）。
- [ ] 窗口由 `Window.show()`/`showDialogAsync()` 自行呈现，Application 不再代为打开窗口（见分册 05）。
- [ ] `main(argc, argv)` 透传参数；`--help`/`--version`、自定义选项与位置参数正确（见分册 05/06）。
- [ ] 公开 API 的所有着色入口只接受 `Brush`，不存在 `Color` 着色特例；窗口边框也必须传 `SolidBrush`（见分册 02/05/06）。
- [ ] 五种窗口模式、DWM 边框画刷（仅 `SolidBrush`）、Mica/Acrylic/Tabbed 背景与 Win10 回退正确（见分册 05/06）。
- [ ] 任意 `Shape` 裁剪（矩形/圆角矩形/圆/椭圆/路径/布尔结果）视觉、AA、命中一致（见分册 02/03/05）。
- [ ] 任意 `Shape` 的填充/描边/虚线/边框/布尔结果命中与绘制一致；裁剪、变换、容差与 BVH 正确（见分册 02/05）。
- [ ] 窗口 resize 立即更新 Viewport；布局在 Compute lane 异步完成；UI 线程无全量重排、过期结果不提交（见分册 01/03/05/09）。
- [ ] 布局未完成期间 `resizeTransform` 同时作用于渲染/命中，视觉与交互一致。
