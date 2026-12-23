# JewelUI 开发计划

> 依据：[DESIGN.md](DESIGN.md) v0.12 与 `docs/design/01–09`。
>
> 本文把总体里程碑拆成可独立提交、可独立验证的步骤（Sx.y）。每一步对应一个 PR 或一组紧密相关的提交；步骤顺序已按依赖关系排列。

---

## 1. 执行原则

1. **Walking skeleton 优先**：先打通“构建 → 窗口 → 事件 → 渲染 → 一帧呈现”，再逐层替换占位实现。
2. **垂直切片**：每一步同时交付公开 API、内部实现、单元/集成测试和最小示例，避免只堆实现不验证。
3. **公开 API 冻结门**：`Brush`、`Shape`、`Element/Widget`、`Theme`、模板 API、动画目标、Window API 在各自步骤末尾做一次公开头文件评审；之后修改必须走 `api` scope 提交。
4. **第三方零泄漏**：`include/jewel/**` 不得包含 Vulkan、FreeType、HarfBuzz、Win32、DWM 头文件；每个里程碑运行 `tests/header_hygiene`。
5. **性能路径后置但接口前置**：实例数据、快照、图集、布局结果等结构在早期定义，优化实现可以后续替换。
6. **文档同步**：行为、公开 API、线程模型变化必须同时更新对应设计分册；设计未定项先在 DESIGN 的“开放问题”记录。
7. **提交规范**：遵循 [CONTRIBUTING.md](../CONTRIBUTING.md) 的 Conventional Commits 格式。

### 1.1 完成定义（DoD）

一个步骤只有同时满足以下条件才算完成：

- Debug 与 Release 均可配置、编译；MSVC 为必测，clang-cl 在 CI 中覆盖。
- 新增/修改行为有对应单元测试；涉及渲染/布局的步骤有 Golden 或基准测试。
- `tests/header_hygiene` 通过；公开头文件不泄漏第三方类型。
- 无新增编译警告；框架代码保持 `-Werror` 基线。
- 相关设计文档与示例同步更新。
- 公开 API 变更经过评审，并记录在对应分册的验证标准中。

---

## 2. 里程碑总览

| 里程碑 | 步骤 | 目标 |
| --- | --- | --- |
| M0 骨架 | S0.1–S0.7 | 构建、核心运行时、Win32 窗口、Vulkan 清屏、`main` 一行启动、`--help/--version` |
| M1 SDF 基元 | S1.1–S1.5 | `Color/Transform`、`Brush`、解析 SDF、SDF 管线、描边/虚线基础 |
| M2 文本 | S2.1–S2.4 | FreeType/HarfBuzz 静态库、字体回退、整形/光栅、文本布局与装饰线 |
| M3 声明式 UI | S3.1–S3.6、S4.1–S4.3 | Element/Widget、Reconcile、布局、绘制、输入、基础控件、MD3 |
| M3.5 风格包 | S4.4、S4.6 | `JEWEL_DESIGN` 切换、Fluent2/fd2、Golden 矩阵 |
| M3.6 控件定制 | S4.5、S4.7 | `PropertyDescriptor`/模板/行为/自定义控件 |
| M4 矢量 | S5.1–S5.7 | Path、布尔、SVG、路径 SDF、虚线、任意 Shape 裁剪与命中 |
| M5 效果与动画 | S6.1–S6.5 | 时间线、动画组、状态机、图层/模糊/亚克力/阴影 |
| M6 多线程与窗口 | S7.1–S7.5 | 窗口模式/DWM、异步布局、多窗口、并行录制、GPU SDF 可选 |
| M7 打磨 | S8.1–S8.4 | 无障碍/IME、Golden/Perf/Fuzz、打包、最终文档与示例 |

依赖关系：

```text
S0 构建与运行时
  ├─ S1 图形/SDF ──► S5 矢量/裁剪/命中
  ├─ S2 文本
  ├─ S3 UI 模型/布局 ──► S4 控件/设计语言/模板
  └─ S0.5–S0.7 平台/渲染/窗口
        ├─ S6 动画/效果
        └─ S7 窗口/异步/多线程
              └─ S8 打磨/发布
```

S2 文本、S1 图形和 S3 的基础部分在 S0 完成后可以并行；S5 依赖 S1 与 S3；S6 依赖 S1/S3；S7 依赖前三者。

---

## 3. 目标目录与关键文件

实施时按以下目录落盘；未列出的实现文件按同一模块就近添加。

```text
JewelUI/
├─ CMakeLists.txt
├─ CMakePresets.json
├─ cmake/
│  ├─ CompilerOptions.cmake
│  ├─ JewelTargets.cmake
│  ├─ ThirdParty.cmake
│  ├─ DesignSelection.cmake
│  ├─ ShaderCompile.cmake
│  └─ JewelConfig.cmake.in
├─ include/jewel/
│  ├─ jewel.hpp
│  ├─ core/
│  │  ├─ export.hpp
│  │  ├─ version.hpp
│  │  ├─ object.hpp
│  │  ├─ ref.hpp
│  │  ├─ dispatcher_object.hpp
│  │  ├─ property.hpp
│  │  ├─ observable_collection.hpp
│  │  ├─ computed.hpp
│  │  ├─ binding.hpp
│  │  ├─ dispatcher.hpp
│  │  ├─ scheduler.hpp
│  │  ├─ task.hpp
│  │  ├─ result.hpp
│  │  ├─ log.hpp
│  │  └─ async_value.hpp
│  ├─ graphics/
│  │  ├─ color.hpp
│  │  ├─ geometry.hpp
│  │  ├─ transform.hpp
│  │  ├─ brush.hpp
│  │  ├─ bitmap.hpp
│  │  ├─ shape.hpp
│  │  ├─ path.hpp
│  │  ├─ dash_style.hpp
│  │  ├─ stroke_style.hpp
│  │  ├─ clip.hpp
│  │  ├─ svg_image.hpp
│  │  └─ hit_test.hpp
│  ├─ text/
│  │  ├─ font_family.hpp
│  │  ├─ font.hpp
│  │  ├─ text_style.hpp
│  │  ├─ text_layout.hpp
│  │  └─ text_decoration.hpp
│  ├─ ui/
│  │  ├─ element.hpp
│  │  ├─ widget.hpp
│  │  ├─ control.hpp
│  │  ├─ content_control.hpp
│  │  ├─ paint_context.hpp
│  │  ├─ window.hpp
│  │  ├─ window_options.hpp
│  │  ├─ application.hpp
│  │  ├─ command_line.hpp
│  │  ├─ templates/
│  │  │  ├─ property_descriptor.hpp
│  │  │  ├─ control_template.hpp
│  │  │  ├─ template_binding.hpp
│  │  │  └─ template_registry.hpp
│  │  └─ behaviors/
│  │     ├─ behavior.hpp
│  │     └─ behavior_handle.hpp
│  ├─ animation/
│  │  ├─ easing.hpp
│  │  ├─ timeline.hpp
│  │  ├─ tween.hpp
│  │  ├─ keyframes.hpp
│  │  ├─ property_target.hpp
│  │  ├─ brush_target.hpp
│  │  └─ animation_handle.hpp
│  └─ style/
│     ├─ design_pack.hpp
│     ├─ theme.hpp
│     ├─ color_role.hpp
│     ├─ type_style.hpp
│     ├─ shape_scale.hpp
│     ├─ elevation.hpp
│     ├─ motion_spec.hpp
│     └─ active_design.hpp          # 生成头
├─ src/
│  ├─ core/
│  ├─ graphics/
│  ├─ text/
│  ├─ ui/
│  │  ├─ controls/
│  │  ├─ templates/
│  │  └─ behaviors/
│  ├─ style/
│  │  ├─ md3/
│  │  └─ fluent2/
│  ├─ render/
│  │  ├─ api/
│  │  └─ vulkan/
│  ├─ platform/
│  │  ├─ api/
│  │  └─ win32/
│  └─ detail/
├─ third_party/
├─ shaders/
├─ tests/
│  ├─ unit/
│  ├─ golden/
│  ├─ perf/
│  ├─ fuzz/
│  └─ header_hygiene/
├─ samples/
└─ docs/
```

---

## 4. 分阶段任务

## 阶段 0：工程骨架与运行时地基（M0）

### S0.1 工程骨架与构建矩阵

**目标**：建立可配置、可编译、可测试的空工程，所有后续模块有明确 target。

**新增/修改文件**

- `CMakeLists.txt`、`CMakePresets.json`
- `cmake/CompilerOptions.cmake`
- `cmake/JewelTargets.cmake`
- `cmake/ThirdParty.cmake`
- `cmake/DesignSelection.cmake`
- `include/jewel/jewel.hpp`
- `include/jewel/core/export.hpp`
- `include/jewel/core/version.hpp`
- `tests/CMakeLists.txt`
- `tests/header_hygiene/include_all.cpp`
- `tests/header_hygiene/forbidden_includes.txt`
- `samples/CMakeLists.txt`、`samples/hello_world/main.cpp`
- `.clang-format`、`.clang-tidy`、`.editorconfig`

**类/函数/配置**

- `JEWEL_API`、`JEWEL_VERSION_MAJOR/MINOR/PATCH`、C++20 `static_assert`。
- CMake target 占位：`jewel_core`、`jewel_graphics`、`jewel_text`、`jewel_ui`、`jewel_style_api`、`jewel_render_api`、`jewel_platform_api`、`jewel`。
- 缓存变量：`JEWEL_PLATFORM`、`JEWEL_RENDERER`、`JEWEL_DESIGN`、`JEWEL_DESIGN_MULTI`、`JEWEL_BUILD_TESTS`、`JEWEL_BUILD_SAMPLES`、`JEWEL_ENABLE_VULKAN_VALIDATION`、`JEWEL_USE_LTO`、`JEWEL_STATIC_CRT`。

**验收**

- `cmake --preset windows-msvc-debug` / `windows-msvc-release` 可配置。
- 所有 target 可构建；示例输出版本号。
- `header_hygiene` 通过；每个公开头可独立编译。

### S0.2 Object、Ref、Result、Log

**目标**：确定对象生命周期、弱引用、错误与日志的底层契约。

**新增/修改文件**

- `include/jewel/core/object.hpp`
- `include/jewel/core/ref.hpp`
- `include/jewel/core/dispatcher_object.hpp`
- `include/jewel/core/result.hpp`
- `include/jewel/core/log.hpp`
- `src/core/object.cpp`
- `src/core/log.cpp`
- `tests/unit/core/object_tests.cpp`
- `tests/unit/core/ref_tests.cpp`
- `tests/unit/core/result_tests.cpp`

**类/函数**

- `Object`：侵入式引用计数、`addRef/release`、调试名。
- `Ref<T>`、`WeakRef<T>`：move/copy、`lock()`、跨线程安全。
- `DispatcherObject`：线程归属断言、`checkAccess()`。
- `Result<T>`、`Error`、`ErrorCode`。
- `LogLevel`、`log()`、`JEWEL_ASSERT`、`JEWEL_VERIFY`。

**验收**

- 循环引用、跨线程释放、空 `WeakRef` 测试通过。
- Debug 构建能捕获错误线程访问。
- 公开头不泄漏内部引用计数实现。

### S0.3 Property、ObservableCollection、Computed、Binding

**目标**：打通 UI 数据自动更新链路。

**新增/修改文件**

- `include/jewel/core/property.hpp`
- `include/jewel/core/subscription.hpp`
- `include/jewel/core/observable_object.hpp`
- `include/jewel/core/observable_collection.hpp`
- `include/jewel/core/computed.hpp`
- `include/jewel/core/binding.hpp`
- `src/core/property.cpp`
- `src/core/binding.cpp`
- `tests/unit/core/property_tests.cpp`
- `tests/unit/core/binding_tests.cpp`
- `tests/unit/core/collection_tests.cpp`
- `tests/unit/core/computed_tests.cpp`

**类/函数**

- `Property<T>`：`get/set/subscribe`、变更合并、任意线程安全。
- `Subscription`：RAII 退订。
- `ObservableObject`、`CollectionChange`、`ObservableCollection<T>`。
- `Computed<T>`：依赖追踪、失效重算、循环检测。
- `Binding<T>`、`BindingMode`、`bind`/`bindTwoWay`/`bindItems`。

**验收**

- 1 万次跨线程 `set` 合并后最终值正确。
- 绑定源销毁后 1 帧内断开；无回调泄漏。
- `Computed` 动态分支依赖正确。

### S0.4 Dispatcher、Scheduler、Task、FrameClock

**目标**：建立 UI/工作线程调度与协程基础。

**新增/修改文件**

- `include/jewel/core/dispatcher.hpp`
- `include/jewel/core/scheduler.hpp`
- `include/jewel/core/task.hpp`
- `include/jewel/core/async_value.hpp`
- `include/jewel/core/frame_clock.hpp`
- `src/core/dispatcher.cpp`
- `src/core/scheduler.cpp`
- `src/core/frame_clock.cpp`
- `tests/unit/core/dispatcher_tests.cpp`
- `tests/unit/core/task_tests.cpp`

**类/函数**

- `Dispatcher`：`post`、`invoke`、`invokeAsync`、`runPending`、合并队列。
- `Lane`、`Scheduler::run/post`、工作窃取、`std::stop_token`。
- `Task<T>`、`AsyncValue<T>`、取消与异常传播。
- `FrameClock`、`FrameTime`、单调时间基准。

**验收**

- UI 线程任务顺序确定；跨线程投递带超时检测。
- `Task` 取消无泄漏；`AsyncValue` 状态转换正确。
- 线程 sanitizer/并发压力测试通过。

### S0.5 Platform API 与 Win32 窗口壳

**目标**：打开原生窗口、处理 DPI/输入/消息循环，暂不渲染。

**新增/修改文件**

- `src/platform/api/native_handle.hpp`
- `src/platform/api/display.hpp`
- `src/platform/api/input.hpp`
- `src/platform/api/window.hpp`
- `src/platform/api/platform.hpp`
- `src/platform/win32/win32_internal.hpp`
- `src/platform/win32/win32_platform.cpp`
- `src/platform/win32/win32_window.cpp`
- `src/platform/win32/win32_dpi.cpp`
- `src/platform/win32/win32_input.cpp`
- `tests/unit/platform/display_tests.cpp`
- `samples/hello_world/main.cpp`（临时直接调用平台层）

**类/函数**

- `NativeHandle`、`WindowDesc`、`DisplayInfo`。
- `IPlatform`、`IWindow`、`IInputSink`。
- `Win32Platform`：COM、DPI awareness、消息循环。
- `Win32Window`：创建/显示/隐藏/关闭、`WM_SIZE`、`WM_DPICHANGED`。
- `InputTranslator`：鼠标/键盘/触摸转统一事件。

**验收**

- 空白窗口可创建、缩放、跨显示器移动；DPI 变化不崩溃。
- 输入事件顺序稳定；窗口关闭退出消息循环。
- 平台内部头不进入公开 include。

### S0.6 Render API 与 Vulkan 清屏

**目标**：打通 Surface/Swapchain/命令提交/呈现。

**新增/修改文件**

- `src/render/api/render_device.hpp`
- `src/render/api/swapchain.hpp`
- `src/render/api/frame_encoder.hpp`
- `src/render/api/scene.hpp`
- `src/render/vulkan/vulkan_loader.cpp`
- `src/render/vulkan/vulkan_device.cpp`
- `src/render/vulkan/vulkan_swapchain.cpp`
- `src/render/vulkan/vulkan_command.cpp`
- `src/render/vulkan/vulkan_frame.cpp`
- `src/render/vulkan/vulkan_internal.hpp`
- `shaders/clear.hlsl`
- `cmake/ShaderCompile.cmake`

**类/函数**

- `IRenderDevice`、`ISwapchain`、`IFrameEncoder`。
- `VulkanLoader`：动态加载 `vulkan-1.dll`。
- `VulkanDevice`：实例/物理设备/逻辑设备/队列。
- `VulkanSwapchain`：创建、重建、呈现。
- `VulkanFrame`：命令池、栅栏、信号量、三缓冲。

**验收**

- 窗口清屏颜色稳定；resize 重建 swapchain 无验证层错误。
- 设备丢失可检测并重建。
- 渲染线程独占 GPU 资源；UI 线程不直接调用 Vulkan。

### S0.7 Application、CommandLine 与最小 Window

**目标**：`main` 一行启动、命令行解析、窗口呈现由 `Window` 自己完成。

**新增/修改文件**

- `include/jewel/ui/application.hpp`
- `include/jewel/ui/command_line.hpp`
- `include/jewel/ui/window.hpp`
- `include/jewel/ui/window_options.hpp`
- `include/jewel/ui/element.hpp`（最小占位）
- `src/ui/application.cpp`
- `src/ui/command_line.cpp`
- `src/ui/window.cpp`
- `src/ui/window_registry.cpp`
- `samples/hello_world/main.cpp`

**类/函数**

- `Application`、`ApplicationOptions`、`Application::run<TApp>(argc, argv, options)`。
- `CommandLineOption`、`CommandLine`、`onConfigure`。
- 内置 `--help`、`--version`、`--design`、`--log-level`、`--`。
- `WindowOptions`、`Window::show/hide/close`、`Window::size/title/content`。
- `DialogResult`、`DialogOutcome` 占位。

**验收**

- `main` 只调用 `Application::run<App>(argc, argv)`。
- `--help`/`--version` 可用；未知选项报错。
- 窗口通过 `Window::show()` 打开并清屏；`Application` 不提供打开窗口 API。

---

## 阶段 1：图形基元与 SDF（M1）

### S1.1 Color、Geometry、Transform2D

**目标**：建立所有图形共享的值类型与变换语义。

**新增/修改文件**

- `include/jewel/graphics/color.hpp`
- `include/jewel/graphics/geometry.hpp`
- `include/jewel/graphics/transform.hpp`
- `src/graphics/color.cpp`
- `src/graphics/transform.cpp`
- `tests/unit/graphics/color_tests.cpp`
- `tests/unit/graphics/transform_tests.cpp`
- `tests/unit/graphics/geometry_tests.cpp`

**类/函数**

- `Color`：RGBA、预乘/非预乘、sRGB、`fromHex/fromArgb`。
- `Point`、`Size`、`Rect`、`Thickness`、`CornerRadii`、`CornerSmoothing`。
- `Transform2D`：translate/scale/rotate/skew/reflection/around/then/inverse/transformPoint/transformBounds。
- `TransformOrigin`、`StrokeScaling`。

**验收**

- 变换组合与逆变换数值测试通过；奇异矩阵处理正确。
- 镜像后绕数方向/包围盒测试正确。
- 所有类型为值语义、可跨线程复制。

### S1.2 Brush 家族与 Bitmap/ImageBrush

**目标**：公开 API 的所有着色入口统一为 `Brush`。

**新增/修改文件**

- `include/jewel/graphics/brush.hpp`
- `include/jewel/graphics/bitmap.hpp`
- `include/jewel/graphics/solid_brush.hpp`
- `include/jewel/graphics/gradient_brush.hpp`
- `include/jewel/graphics/image_brush.hpp`
- `include/jewel/graphics/blur_brush.hpp`
- `include/jewel/graphics/acrylic_brush.hpp`
- `src/graphics/brush.cpp`
- `src/graphics/image_brush.cpp`
- `src/graphics/bitmap.cpp`
- `tests/unit/graphics/brush_tests.cpp`
- `tests/unit/graphics/image_brush_tests.cpp`

**类/函数**

- `Brush`：不可变值句柄、类型擦除、相等/哈希、`Solid/Linear/Radial/Sweep/Image/Blur/Acrylic`。
- `SolidBrush`、`LinearGradientBrush`、`RadialGradientBrush`、`SweepGradientBrush`。
- `ImageBrush`：`Bitmap`、sourceRect、Stretch/Tile/九宫格、tint、transform、采样方式。
- `BlurBrush`、`AcrylicBrush`。
- 画刷变换与渐变 stop 规范化。

**验收**

- 绘制入口不接受 `Color`/`Bitmap` 直传。
- `Brush` 相等性/缓存键稳定；渐变/图像变换测试通过。
- 公开头不包含任何第三方类型。

### S1.3 Shape、BoxShape、EllipseShape、PolygonShape、GroupShape

**目标**：解析 SDF 形状与布尔表达式树。

**新增/修改文件**

- `include/jewel/graphics/shape.hpp`
- `include/jewel/graphics/box_shape.hpp`
- `include/jewel/graphics/ellipse_shape.hpp`
- `include/jewel/graphics/polygon_shape.hpp`
- `include/jewel/graphics/group_shape.hpp`
- `src/graphics/shape.cpp`
- `src/graphics/sdf.cpp`
- `tests/unit/graphics/shape_tests.cpp`
- `tests/unit/graphics/sdf_tests.cpp`

**类/函数**

- `Shape`：`isEmpty/bounds/contains/distance/toPath/transformed`。
- `BoxShape`：四角独立半径/平滑度/四边内缩。
- `EllipseShape`、`PolygonShape`、`PathShape` 前置声明。
- `GroupShape` 与 `BooleanOp`：Union/Intersect/Subtract/Exclude。
- `FillRule`。

**验收**

- 解析 SDF 的符号、边界距离、圆角/内缩测试通过。
- 布尔 `contains` 与参考栅格化一致。
- 镜像/旋转/非均匀缩放的边界判定正确。

### S1.4 SDF 渲染管线与合批

**目标**：把 Shape + Brush 变成实际 GPU 绘制。

**新增/修改文件**

- `src/render/api/scene.hpp`
- `src/render/scene_builder.cpp`
- `src/render/vulkan/pipeline.cpp`
- `src/render/vulkan/batch.cpp`
- `src/render/vulkan/descriptor_set.cpp`
- `src/render/vulkan/instance_buffer.cpp`
- `shaders/ui.hlsl`
- `tests/golden/sdf/basic_shapes.cpp`
- `tests/perf/sdf_batch.cpp`

**类/函数**

- `ShapeItem`、`InstanceData`、`BatchKey`。
- `SceneBuilder`、`Batcher`、`PipelineCache`、`DescriptorSet`。
- uber shader：`SDF_KIND`、`MATERIAL_KIND`、`CLIP_MODE`、`EDGE_MODE`。
- 实例化四边形、局部坐标插值、`fwidth` 抗锯齿。

**验收**

- 矩形/圆角矩形/圆/椭圆/多边形 + 纯色/线性/径向渐变 Golden 通过。
- 4K 边缘无锯齿；draw call 数量符合预算。
- 非均匀缩放/旋转下 AA 宽度正确。

### S1.5 StrokeStyle、DashStyle、BorderStyle 基础

**目标**：统一描边/边框/虚线数据模型，先实现实线与简单虚线。

**新增/修改文件**

- `include/jewel/graphics/stroke_style.hpp`
- `include/jewel/graphics/dash_style.hpp`
- `include/jewel/graphics/border_style.hpp`
- `src/graphics/stroke.cpp`
- `tests/unit/graphics/stroke_tests.cpp`
- `tests/golden/sdf/stroke_basic.cpp`

**类/函数**

- `StrokeStyle`：宽度、cap、join、miterLimit、dash、`StrokeScaling`。
- `DashStyle`：pattern、offset、`adjustToPerimeter`。
- `BorderStyle`：四边独立 brush/width/dash。
- 着色器弧长快速路径（圆角矩形/四边独立边框）。

**验收**

- 实线、圆角连接、端点、基础虚线 Golden 通过。
- 四边宽度/颜色不一致时边框连续。
- 虚线 offset 动画不重建几何（先以 uniform 验证）。

---

## 阶段 2：文本（M2）

### S2.1 FreeType/HarfBuzz 源码引入与静态构建

**目标**：固定版本、可裁剪、无公开头泄漏的文本基础库。

**新增文件**

- `third_party/freetype/**`
- `third_party/harfbuzz/**`
- `third_party/freetype/VERSION.jewel`
- `third_party/harfbuzz/VERSION.jewel`
- `cmake/ThirdParty.cmake`（扩展）
- `cmake/FreeType.cmake`
- `cmake/HarfBuzz.cmake`
- `third_party/THIRD_PARTY_NOTICES.md`

**功能**

- FT 模块裁剪：autofit、TT、CFF、SFNT、颜色/可变字体按需。
- HB 特性裁剪：AAT/Graphite/GLib/GObject 关闭。
- Release 静态库、LTO、`/Gy`、`--gc-sections`、隐藏可见性。
- `VERSION.jewel` 记录来源/哈希/更新日期。

**验收**

- 独立构建 FT/HB 静态库；无警告。
- `dumpbin/nm` 验证未使用模块符号被裁剪。
- 公开头不出现 FT/HB 类型。

### S2.2 FontFamily、Font、FontManager 与回退

**目标**：字体族、首选字体、回退链与系统字体枚举。

**新增/修改文件**

- `include/jewel/text/font_family.hpp`
- `include/jewel/text/font.hpp`
- `src/text/font_manager.cpp`
- `src/text/font_face.cpp`
- `src/text/fallback.cpp`
- `tests/unit/text/font_tests.cpp`
- `tests/unit/text/fallback_tests.cpp`

**类/函数**

- `FontFamily`：名称/文件/泛型族。
- `FontFamilyList`：首选 + 有序回退。
- `Font`：family/fallback/weight/stretch/style/size/features/variations。
- `FontManager`：系统字体枚举、加载、缓存、回退策略。
- 按 run 的字体回退算法；合成粗体/斜体；tofu 诊断。

**验收**

- 中英混排、CJK、emoji、缺字回退测试通过。
- 字体族优先级与显式回退链正确。
- 字体加载缓存线程安全。

### S2.3 整形、光栅化、字形图集

**目标**：HarfBuzz 整形 + FreeType 光栅化 + 灰度/SDF 字形缓存。

**新增/修改文件**

- `src/text/shaper.cpp`
- `src/text/rasterizer.cpp`
- `src/text/glyph_cache.cpp`
- `src/text/glyph_atlas.cpp`
- `src/render/text_atlas.cpp`
- `tests/unit/text/shaping_tests.cpp`
- `tests/unit/text/rasterizer_tests.cpp`
- `tests/golden/text/basic_text.cpp`

**类/函数**

- `Shaper`、`ShapedRun`、`GlyphRun`。
- `Rasterizer`：灰度 A8、SDF 字形、彩色字形。
- `GlyphCache`、`GlyphAtlas`：键包含 font/size/DPI/weight/style/features。
- 图集 LRU、上传队列、字形实例数据。

**验收**

- Latin/CJK/emoji 整形与字形位置正确。
- 小字号灰度清晰；缩放/旋转使用 SDF 字形。
- 10,000 字形单帧合批 ≤ 2 draw。

### S2.4 TextStyle、TextLayout、装饰线

**目标**：文本度量、断行、装饰线与文本命中基础。

**新增/修改文件**

- `include/jewel/text/text_style.hpp`
- `include/jewel/text/text_layout.hpp`
- `include/jewel/text/text_decoration.hpp`
- `src/text/text_layout.cpp`
- `src/text/line_breaker.cpp`
- `src/text/text_metrics.cpp`
- `tests/unit/text/layout_tests.cpp`
- `tests/golden/text/decorations.cpp`

**类/函数**

- `TextStyle`：`Font`、lineHeight、letterSpacing、decorations。
- `TextDecoration`：underline/overline/strikethrough、brush、thickness、offset、dash。
- `TextLayout`：宽度/高度、行、run、光标位置、命中框。
- 换行、对齐、省略号、双向文本占位。

**验收**

- 中英混排宽度/行高正确；装饰线在缩放/DPI 下位置正确。
- 文本布局缓存命中；布局 worker 可读取不可变 `TextLayout`。
- 文本命中与绘制一致（行框/字形簇）。

---

## 阶段 3：UI 模型与布局（M3）

### S3.1 Element、Widget、Control、ContentControl

**目标**：建立声明式元素与保留控件树。

**新增/修改文件**

- `include/jewel/ui/element.hpp`
- `include/jewel/ui/widget.hpp`
- `include/jewel/ui/control.hpp`
- `include/jewel/ui/content_control.hpp`
- `src/ui/element.cpp`
- `src/ui/widget.cpp`
- `tests/unit/ui/widget_tests.cpp`

**类/函数**

- `Element`：不可变值、type/key/children/version、`Key << id`。
- `Widget`：视觉属性、`measure/arrange/paint`、`invalidate*`、`hitTest`、`hitTestShape`、`hitTestCore`。
- `Control`：enabled/tabIndex/focusable/templateOverride/behaviors。
- `ContentControl`：单一内容、内容模板。
- `Component` 基类（构建函数）。

**验收**

- 控件属性变更只触发对应失效；未挂载 setter 不创建资源。
- 自定义控件仅实现 measure/paint 可工作。
- 公开头不泄漏内部 Widget 指针。

### S3.2 Reconciler

**目标**：Element 差量更新到 Widget 树。

**新增/修改文件**

- `src/ui/reconciler.cpp`
- `src/ui/component.cpp`
- `include/jewel/ui/component.hpp`
- `tests/unit/ui/reconciler_tests.cpp`

**类/函数**

- `Reconciler::reconcile(Element, Widget&)`。
- 结构复用、key 匹配、插入/移除/移动、属性更新。
- 绑定挂载/卸载、动画状态迁移。
- 结构变化只重建对应子树。

**验收**

- 列表重排保 key 状态（焦点/滚动/动画）。
- 条件分支插入/移除无泄漏；相同树零重建。
- 普通属性变化不触发结构重建。

### S3.3 LayoutEngine、LayoutSnapshot、LayoutResult

**目标**：两遍布局，接口支持后续异步快照。

**新增/修改文件**

- `include/jewel/ui/layout.hpp`
- `src/ui/layout_engine.cpp`
- `src/ui/layout_snapshot.cpp`
- `src/ui/layout_result.cpp`
- `tests/unit/ui/layout_tests.cpp`
- `tests/perf/layout_bench.cpp`

**类/函数**

- `LayoutEngine::measure/arrange`。
- `LayoutSnapshot`：不可变节点/约束/子节点。
- `LayoutResult`：每节点 bounds/contentBounds/clip/scrollExtent。
- 布局缓存键 `(availableSize, contentVersion, dpiScale, themeVersion)`。
- 首版同步布局；快照结构先落地，异步在 S7.2 接入。

**验收**

- 约束传播、Stretch/Alignment、缓存命中正确。
- 树结构不变时布局零分配（或分配预算内）。
- `LayoutSnapshot/Result` 可跨线程只读。

### S3.4 PaintContext、DisplayList、SceneSnapshot

**目标**：控件绘制输出不可变显示列表并进入场景。

**新增/修改文件**

- `include/jewel/ui/paint_context.hpp`
- `src/ui/paint_context.cpp`
- `src/ui/display_list.cpp`
- `src/ui/scene_builder.cpp`
- `src/render/api/scene.hpp`（扩展）
- `tests/unit/ui/paint_tests.cpp`
- `tests/golden/ui/basic_paint.cpp`

**类/函数**

- `PaintContext::drawShape/drawText/drawSvg`（图像只是一类画刷，走 `drawShape`）。
- `pushClip/popClip/pushLayer/popLayer`。
- `DisplayList`：不可变指令序列、缓存键、脏区。
- `SceneSnapshot`：layers/items/channels/gradients/damage/viewport/layoutSize。

**验收**

- 绘制顺序、裁剪、图层嵌套正确。
- 显示列表按版本缓存；纯合成属性变化不重建。
- 只有 `Brush` 着色入口。

### S3.5 InputRouter、FocusManager、基础命中

**目标**：事件从平台进入控件树。

**新增/修改文件**

- `include/jewel/ui/input.hpp`
- `src/ui/input_router.cpp`
- `src/ui/focus_manager.cpp`
- `src/ui/hit_test.cpp`
- `tests/unit/ui/input_tests.cpp`

**类/函数**

- `PointerEventArgs`、`KeyEventArgs`、`TextInputEventArgs`、`FocusEventArgs`。
- `InputRouter`：捕获/目标/冒泡、pointer capture、悬停。
- `FocusManager`：Tab 链、焦点进入/离开、键盘导航。
- 命中先使用 layout bounds + `hitTestShape`；S5.5 替换为任意 Shape 精确命中。

**验收**

- 事件路由顺序正确；捕获/释放无丢失。
- 焦点链、键盘导航、Esc/Tab 行为正确。
- 坐标经过 DPI/变换反算。

### S3.6 内建布局控件

**目标**：Stack/Grid/Dock/Wrap/Canvas/ScrollViewer 的测量与排列。

**新增/修改文件**

- `include/jewel/ui/controls/stack.hpp`
- `include/jewel/ui/controls/grid.hpp`
- `include/jewel/ui/controls/dock.hpp`
- `include/jewel/ui/controls/wrap.hpp`
- `include/jewel/ui/controls/canvas.hpp`
- `include/jewel/ui/controls/scroll_viewer.hpp`
- `src/ui/controls/stack.cpp`
- `src/ui/controls/grid.cpp`
- `src/ui/controls/dock.cpp`
- `src/ui/controls/wrap.cpp`
- `src/ui/controls/canvas.cpp`
- `src/ui/controls/scroll_viewer.cpp`
- `tests/unit/ui/layout_controls_tests.cpp`
- `tests/golden/ui/layout_controls.cpp`

**类/函数**

- `Stack`、`Row`、`Column`、`Grid`、`Dock`、`Wrap`、`Canvas`。
- `ScrollViewer`：视口、滚动条、内容测量、虚拟化基础。
- 附加属性：`Grid::row/column/rowSpan/columnSpan`、`Dock::side`、`Canvas::left/top`。

**验收**

- 各布局在 0/有限/无限约束下正确。
- 嵌套布局、滚动、虚拟化视口测试通过。
- 布局缓存命中率 > 95%。

---

## 阶段 4：控件、设计语言与定制（M3/M3.5/M3.6）

### S3.7 声明式构建面（S3.6 之后的补强）

**目标**：`Row().spacing(8).children({...})` 式的声明树能在今天的代码上编译、挂载并 diff，
而不是只能直接操纵保留对象。

**新增/修改文件**

- `include/jewel/core/dispatcher_object.hpp`：脱离模式（`isAttached()`）。
- `include/jewel/ui/element.hpp`：附加属性共用 属性管道（`Grid::Row << value` 或 `Grid::Row << binding`）。
- `include/jewel/ui/widget.hpp`：`children({...})`、`declaredChildren_`、通用附件存储。
- `src/ui/element_payloads.hpp`：容器与行为的 `ElementPayload`。
- `src/ui/controls/builtin_factories.{hpp,cpp}` + `src/ui/widget_factory.cpp`：内置工厂表（后于
  S6.6 之后的裁剪改造中删除，改由元素自带工厂，见该节）。
- `src/ui/reconciler.cpp`：附件回放、宿主自身属性 patch。
- `tests/unit/ui/element_build_tests.cpp`

**类/函数**

- 免 Dispatcher 构造的构建器；`Widget::children(std::initializer_list<Element>)`。
- `Grid::cell`/`Dock::dock`/`Canvas::place` 生成带附加属性的子元素。
- `WidgetFactoryRegistry` 的内置回退（已删除，改由元素自带工厂）。

**验收**

- 同一声明树 reconcile 出的几何与保留对象路径逐节点一致。
- 相同声明重复 reconcile 零 mount/unmount/move，不同属性只 patch。
- 内建容器无需注册即可挂载。

---

### S4.1 Theme、DesignPack、tokens

**目标**：运行时主题与编译期设计语言的分层。

**新增/修改文件**

- `include/jewel/style/design_pack.hpp`
- `include/jewel/style/theme.hpp`
- `include/jewel/style/color_role.hpp`
- `include/jewel/style/type_style.hpp`
- `include/jewel/style/shape_scale.hpp`
- `include/jewel/style/elevation.hpp`
- `include/jewel/style/motion_spec.hpp`
- `include/jewel/style/active_design.hpp`（生成）
- `src/style/theme.cpp`
- `src/style/design_pack.cpp`
- `tests/unit/style/theme_tests.cpp`

**类/函数**

- `DesignPack`：token 基表、模板提供者、默认动效。
- `Theme`：Light/Dark/HighContrast、accent、density、motionScale。
- `ColorRole`、`TypeStyle`、`ShapeScale`、`ElevationStyle`、`MotionSpec`。
- `Theme::brush/typeStyle/shape/elevation/motion/windowBackdrop`。
- `withAccent/withContrast/withMotionScale`。

**验收**

- 主题不可变快照；切换只更新 token 派生值。
- 标准控件源码零硬编码颜色/字体/动效时长。
- `JEWEL_DESIGN` 未选中包不进入二进制。

### S4.2 MD3 设计语言包

**目标**：默认外观 MD3 可运行。

**新增/修改文件**

- `src/style/md3/md3_pack.cpp`
- `src/style/md3/color_scheme.cpp`
- `src/style/md3/type_scale.cpp`
- `src/style/md3/shape_scale.cpp`
- `src/style/md3/motion.cpp`
- `src/style/md3/templates/button.cpp`
- `src/style/md3/templates/text_field.cpp`
- `tests/golden/style/md3_light.cpp`
- `tests/golden/style/md3_dark.cpp`
- `tests/golden/style/md3_high_contrast.cpp`

**类/函数**

- `Md3DesignPack`、MD3 color roles/type scale/shape/elevation/state layers。
- Button/TextBox/Card/Dialog/Navigation 默认模板。
- 动效 token 映射。

**验收**

- MD3 Light/Dark/HighContrast Golden 通过。
- 默认 `JEWEL_DESIGN=everyday` 示例外观正确（`md3` 仍可显式选择）。
- token 对比度检查通过。

### S4.3 基础控件

**目标**：可组合出计数器、表单和列表示例。

**新增/修改文件**

- `include/jewel/ui/controls/text_block.hpp`
- `include/jewel/ui/controls/button.hpp`
- `include/jewel/ui/controls/border.hpp`
- `include/jewel/ui/controls/image.hpp`
- `include/jewel/ui/controls/text_box.hpp`
- `include/jewel/ui/controls/toggle_switch.hpp`
- `src/ui/controls/text_block.cpp`
- `src/ui/controls/button.cpp`
- `src/ui/controls/border.cpp`
- `src/ui/controls/image.cpp`
- `src/ui/controls/text_box.cpp`
- `src/ui/controls/toggle_switch.cpp`
- `tests/unit/ui/controls_tests.cpp`
- `tests/golden/controls/basic.cpp`

**类/函数**

- `TextBlock`：font/family/fallback/style/decorations/foreground。
- `Button`：content/command/click/state。
- `Border`：background/border/corner/padding。
- `Image`：`ImageBrush`（位图 + 拉伸/平铺/九宫格/色调），控件自身只提供几何与圆角；`Image(Bitmap)` 默认 `Stretch::Auto`（放不下时等比缩小，放得下保持原尺寸）。
- `TextBox`：文本、选择、光标、IME 占位。
- `ToggleSwitch`：checked/state。

**验收**

- 计数器示例 ≤ 100 行（不含 main）。
- 控件支持鼠标/键盘/焦点/禁用态。
- 控件模板可替换且不改逻辑。

### S4.4 Template、TemplateBinding、PropertyDescriptor、TemplateRegistry

**目标**：用户可替换控件外观。

**新增/修改文件**

- `include/jewel/ui/templates/control_template.hpp`
- `include/jewel/ui/templates/template_binding.hpp`
- `include/jewel/ui/templates/template_part.hpp`
- `include/jewel/ui/templates/template_registry.hpp`
- `src/ui/templates/template_instantiation.cpp`（内部头 `src/ui/templates/template_instantiation.hpp`）
- `src/ui/templates/template_registry.cpp`
- `tests/unit/ui/template_tests.cpp`
- `samples/custom_button_template/main.cpp`

`PropertyDescriptor<T>` 已在 S3.4 落地（`include/jewel/ui/property_descriptor.hpp`），模板复用同一套 key，不再另立一份。

**类/函数**

- `PropertyDescriptor<T>`、`TemplateBinding<T>`、`TemplatePart`。
- `ControlTemplate`（build + parts）、`TemplateRegistry`。
- 模板优先级：实例 > registry > DesignPack > 控件默认。
- parts 生命周期与状态保持。

**验收**

- 不改框架源码替换 Button 模板。
- 模板绑定只更新目标，不重建模板树。
- parts 在模板切换时正确 attach/detach。

### S4.5 Behavior 与自定义控件

**目标**：用户可附加行为、子类化控件。

**新增/修改文件**

- `include/jewel/ui/behaviors/behavior.hpp`
- `include/jewel/ui/behaviors/behavior_handle.hpp`
- `src/ui/behaviors/behavior_collection.cpp` 与 `behavior_collection.hpp`
- `src/ui/behaviors/behavior_handle.cpp`
- `tests/unit/ui/behavior_tests.cpp`
- `samples/custom_control/main.cpp`

**类/函数**

- `Behavior`：attach/detach、priority、eventOrder、suppressDefault。
- `BehaviorHandle`：RAII。
- 事件过滤、行为冲突/循环检测。
- 自定义控件示例：继承 `Control`，实现 measure/arrange/paint/hitTest。

**验收**

- 多个行为顺序确定；detach 无回调泄漏。
- 自定义控件可换模板、支持焦点/命中/无障碍名称。

### S4.6 Fluent2 / fd2 设计语言包

**目标**：编译期切换外观，业务代码不变。

**新增/修改文件**

- `src/style/fluent2/fluent2_pack.cpp`
- `src/style/fluent2/color_scheme.cpp`
- `src/style/fluent2/type_scale.cpp`
- `src/style/fluent2/shape_scale.cpp`
- `src/style/fluent2/motion.cpp`
- `src/style/fluent2/templates/button.cpp`
- `tests/golden/style/fluent2_light.cpp`
- `tests/golden/style/fluent2_dark.cpp`

**类/函数**

- `Fluent2DesignPack`、Fluent token 映射。
- `JEWEL_DESIGN=fluent2`/`fd2` 选择。
- 与 MD3 共享控件逻辑，仅模板/token 差异。

**验收**

- 同一示例切换 md3/fd2 无需改业务代码。
- 未选中包不出现在二进制。
- 双风格 Golden 矩阵通过。

### S4.7 Golden 与定制回归

**目标**：把控件/风格/定制纳入自动验证。

**新增/修改文件**

- `tests/golden/ui/controls_md3.cpp`
- `tests/golden/ui/controls_fluent2.cpp`
- `tests/golden/ui/custom_template.cpp`
- `tests/unit/ui/control_state_tests.cpp`
- `scripts/check_hardcoded_style.ps1`（或 CI 脚本）

**验收**

- 控件状态（normal/hover/pressed/disabled/focus）Golden 通过。
- 硬编码颜色/字体/动效时长扫描通过。
- 模板/行为/自定义控件回归测试纳入 CI。

**状态**：完成（S4.7）

- 控件状态：`tests/unit/ui/control_state_tests.cpp`（`ctest` 组 `ui.controlstate`）+ Golden
  `tests/golden/ui/control_states.cpp`。悬停与按处分两帧渲染，因为捕获期间悬停被冻结在
  捕获目标上；按下会把焦点交回窗口，第二帧因此能同时验证"焦点环消失"。
- 自定义模板：`tests/golden/ui/custom_template.cpp` 把同一按钮渲染两份（套模板 / 内置外观），
  用像素证明 `paintsOwnVisual()` 切换与 `PART_Label` 绑定。
- 硬编码样式扫描：`scripts/check_hardcoded_style.ps1` + `ctest hardcoded_style`；顺带把
  `ScrollViewer` 滑块的写死灰色改成主题 `Outline` 角色（`kThumbOpacity` 只调不透明度）。
- 偏差：`tests/golden/ui/controls_fluent2.cpp` 暂缓——Fluent2 设计包（S4.6）仍在搁置，等设计包
  落地后补；其余回归（`[template]`、`[behavior]`、`[controlstate]`、`[golden]`）已在 CTest 中。

---

## 阶段 5：矢量、SVG、布尔、命中与裁剪（M4）

**架构约定（阶段五的硬约束，不得偏离）**

1. 几何只有 `Shape` 一个货币：命中、裁剪、绘制都只认它，渲染层只为它生成实例。
2. 任意轮廓的公开写法只有两种——`PathShape{.figures = {...}}` 与
   `PathShape::parse("M … L … Z")`。`Path` 是派生几何（扁平化结果），
   `detail::PathBuilder` 是内部累加器，二者都不属于使用方接口。
3. 每个几何三件齐备：`contains`/`distance`（CPU 命中）、`toPath()`（扁平轮廓）、
   `describeShape` 分支（能解析时的渲染快路径）。缺一即「能命中却画不出来」。
4. 渲染层没有「不支持」：解析基元走闭式距离，其余经 `Shape::toPath()` 烘焙距离场，
   因此「能命中的形状」与「能画的形状」永远一致。
5. 不新增形状控件族：WPF 的 `Rectangle`/`Ellipse`/`Line`/`Polyline`/`Polygon`/`Path`
   在本框架里都是「`Shape` 值 + `Border`（`shape(...)` + `stretch`）」。

### S5.1 几何收口与声明式路径

**目标**：把任意轮廓接到唯一的几何货币上——`Shape::toPath()`、声明式 `PathShape`、
派生 `Path`，以及布尔组合的路径化。

**新增/修改文件**

- `include/jewel/graphics/shape.hpp`（`Shape::toPath()`）
- `include/jewel/graphics/path.hpp`（派生几何 `Path`、`booleanOp`）
- `include/jewel/graphics/path_shape.hpp`（`PathShape`/`PathFigure`/七种 segment/`parse`）
- `include/jewel/graphics/detail/path_builder.hpp`（内部累加器）
- `src/graphics/path.cpp`、`path_shape.cpp`、`path_parser.cpp`、`path_builder.cpp`、
  `path_boolean.cpp`、`path_cache.{hpp,cpp}`、`path_internal.hpp`
- `src/graphics/shape.cpp`（`PathNode`、六个节点的 `toPath()`）
- `tests/unit/graphics/path_tests.cpp`、`path_shape_tests.cpp`、`boolean_tests.cpp`

**类/函数**

- `PathShape`：`figures`/`fillRule`、`isEmpty`、`toPath`、`operator Shape`、`parse`。
- 线段：`LineSegment`/`PolyLineSegment`/`QuadraticBezierSegment`/
  `PolyQuadraticBezierSegment`/`BezierSegment`/`PolyBezierSegment`/`ArcSegment`。
- `Path`：`bounds`/`contains`/`distance`/`transformed`/`subpath`/`hash`/`operator Shape`。
- `Shape::toPath()`：盒/椭圆/多边形/路径给出与命中一致的轮廓，布尔组合递归转路径后
  再做布尔运算。
- `booleanOp`：半边排列 + 面分解，结果按 `NonZero` 重构，按（A、B、op）缓存。

**验收**

- 声明式几何与逐条命令展开的路径逐位相等。
- 迷你语言 `M/m L/l H/h V/v C/c S/s Q/q T/t A/a Z/z` 可解析；畸形数据返回
  `Result`，不抛异常。
- `Shape::toPath()` 与 `contains`/`distance` 一致：随机形状的采样点内外判定相同。
- 布尔：随机星形组合无自交、容斥面积恒等式成立、近切薄楔形不丢结果。

**状态**：完成（S5.1）

- 命名与层定位：`Shape`（几何货币，对应 WPF `Geometry`）→ `PathShape`（声明式，
  对应 `PathGeometry` + `PathFigure`）→ `Path`（派生扁平几何，对应 `StreamGeometry`）。
  累加器从 `Path::Builder` 移到 `jewel/graphics/detail/path_builder.hpp`，公开接口不再
  出现第二套写法；布尔运算的运算入口仍是 `Shape` 的运算符。
- 扁平化容差 0.02 DIP；`transformed` 在控制点上变换后重新扁平化，放大不留折痕。
- 布尔实现为半边排列 + 面分解（每次求交得到顶点图，再按「从反向半边起顺时针第一条
  出边」分面、逐面采样判定内外），因此近切薄楔形不会因为逐边分类的毛刺丢结果。
- 偏差：`tests/fuzz/path_parser_fuzz.cpp`、`boolean_fuzz.cpp` 暂缓——仓库尚无
  libFuzzer 目标，随机用例以 `[path]`/`[boolean]` 单测承担（含 1000 次随机运算）。

### S5.2 渲染回退：任意 `Shape` 可绘制

**目标**：取消 `RenderableShapeKind::Unsupported`。布尔组合、凹多边形、`PathShape`
都通过 `Shape::toPath()` 变成距离场贴图，与命中共用同一份几何。

**新增/修改文件**

- `src/graphics/shape_desc.hpp`（新增 `Path`，携带扁平路径）
- `src/render/path_sdf.hpp`、`path_sdf_rasterizer.cpp`、`path_sdf_cache.cpp`
- `src/render/api/instance.hpp`（`SdfKind::Texture`、`sdfRect`/`sdfInfo`）
- `src/render/scene_builder.cpp`（Path 分支 + 纹理槽）
- `src/render/vulkan/batch.cpp`（纹理槽绑定不再只认图像画刷）
- `shaders/ui.hlsl`（贴图距离求值）
- `tests/golden/sdf/path_fill.cpp`、`tests/unit/render/scene_builder_tests.cpp`

**类/函数**

- 距离场编码：距离写在 alpha 通道（颜色纹理是 sRGB，只有 alpha 线性），线性映射
  到 `[0, 1]` 存储；外扩 2 DIP、每个设备像素 2×2 纹素、单边上限 512。
- 缓存：32 条 LRU，键 = 形状几何哈希 + 缩放桶；贴图槽位与图像画刷共用。
- `describeShape`：布尔组合与 `PathShape` → `Path`；空路径 → `Empty`。

**验收**

- 任意形状树（布尔、凹多边形、路径）→ 场景条目数 == 快照项数，零丢弃。
- 同一圆角矩形分别走解析与贴图两条路线，填充覆盖差 < 1/255。
- 10k 路径压力下贴图缓存不超预算。

**状态**：完成（S5.2），描边与逐边边框按计划留到 S5.3

- `RenderableShapeKind::Unsupported` 现在只表示「新增节点忘了实现 `toPath()`」；
  布尔组合、凹多边形、`PathShape` 都经 `toPath()` 落到 `RenderableShapeKind::Path`。
- 距离编码：`0.5 + 0.5 * clamp(d / range, -1, 1)`，`range = 2 DIP`；解码在片元
  着色器中对称完成，纹素之间线性插值。距离写在 alpha 通道，因为颜色纹理是 sRGB，
  RGB 会被硬件解码。贴图覆盖范围按向上取整后的完整纹素跨度记录，采样归一化不会
  相对几何产生缩放或偏移。
- 贴图覆盖包围盒外各 2 DIP，纹素边长 = 1 /（累计缩放 × DPI × 2），单边上限 512 纹素；
  缓存 32 条 LRU，贴图槽位与图像画刷共用（`batch.cpp` 原先只给图像材质绑槽位）。
  小图标（16/24 DIP）的 1～2 像素描边在一纹素一像素时，双线性距离插值会把边缘糊成
  两像素过渡；2×2 纹素超采样降低插值误差，使小尺寸 SVG 与文字笔画边缘保持清晰。
- 抗锯齿覆盖率改为像素方框内的精确面积积分（`pixelCoverage`，并按实例变换修正尖角处
  的梯度幅值）；亮底深色前景额外做 sRGB 感知的 alpha 补偿，消除线性空间混合导致的
  斜线次像素相位线宽波动。
- 验收实测：`A filled path covers exactly its area`（鞋带面积 vs 渲染面积）、
  `A path can carry a hole`（`EvenOdd` 挖洞）、`A boolean result renders like its
  operand geometry`（布尔结果面积与路径鞋带面积一致）三个 Golden 通过。
- 限制：距离场占掉每批唯一的纹理槽，因此「任意形状 + 图像画刷」在描边/多纹理批次
  落地前显式丢弃（而不是画出错误结果）；路径描边与逐边边框由 S5.3 接通。

### S5.3 描边、虚线、四边独立边框

**目标**：虚线/端点/连接/四边独立边框全链路，且描边只有一套 `StrokeStyle`。

**新增/修改文件**

- `src/graphics/stroke.cpp`（`Path::stroked`）
- `src/graphics/dash.cpp`、`dash_internal.hpp`（`Path::dashed`、`detail::dashPieces`）
- `src/render/api/instance.hpp`（`borderDashPattern`/`borderDashInfo`）
- `src/render/scene_builder.cpp`（逐边虚线打包）
- `shaders/ui.hlsl`（`borderEdge`/`borderDashCoverage`）
- `tests/unit/graphics/dash_tests.cpp`、`tests/golden/sdf/dash_border.cpp`

**类/函数**

- `Path::stroked`：外侧遵守 `cap`/`join`/`miterLimit`，内侧取偏移线交点；闭合轮廓
  生成内外双环、方向相反，填充规则 `NonZero` 挖空。相邻段方向反向（180° 折返，点积
  ≤ -0.9995）时没有有限的斜接交点：圆角连接在顶点补半圆端帽，斜接/斜切退化为两侧法向
  端点，避免弧线切线与下一段折返时线头甩出视口。
- `Path::dashed`：与 SVG `stroke-dasharray` 一致，闭合子路径上跨界实线段合并。
- 任意形状的描边：`Path::stroked()` 展开成轮廓后走 S5.2 的贴图通道，与解析描边
  共用同一个 `StrokeStyle`。

**验收**

- 虚线 pattern/offset/cap/join 与 SVG `stroke-dasharray` 一致。
- 四边独立边框在圆角/非对称内缩下无接缝；虚线相位逐边正确。
- 解析描边与路径展开描边的覆盖差 < 1/255。

**状态**：完成（S5.3）

- `Path::stroked()`（`src/graphics/stroke.cpp`）：外侧遵守 `cap`/`join`/`miterLimit`，
  内侧取两条偏移线的交点——内侧插入圆弧/斜切只会在轮廓内部留下假边，让距离场看到
  并不存在的边界。闭合轮廓生成内外双环、方向相反，`NonZero` 因此挖空。斜接超限退化
  为 `Bevel`；方形端点绕行方向正确（不是把同一侧绕两遍）。
- `Path::dashed()`（`src/graphics/dash.cpp`）：按 SVG `stroke-dasharray` 切分；闭合
  子路径上跨越起点的实线段合并成一条环绕子路径，接缝处没有断口；`adjustToPerimeter`
  拟合整周期。`DashStyle` 的实现从 `stroke.cpp` 移到 `dash.cpp`。
- 四边独立虚线：`InstanceData` 增加 `borderDashPattern[4][4]` / `borderDashInfo[4][4]`
  （608 → 736 字节）；`ui.hlsl` 拆出 `borderEdge()` 与 `dashCoverageFor()`，四条边从
  各自起点（上 +x、右 +y、下 −x、左 −y）按自己的长度铺排相位，改动一条不影响其余。
- 任意轮廓的描边与虚线走 S5.2 的贴图通道：描边在 CPU 侧展开成轮廓，`key.paint` 归为
  `Fill`，着色器只做填充求值。
- 验收实测：`A stroked path keeps its width`（斜向折线的竖直覆盖带 = 线宽 / cos 倾角，
  6/6 虚线的面积比落在 0.35–0.65）、`Each dashed border edge follows its own pattern`、
  `A border dash offset only moves the pattern`、`A dashed border stays seamless with
  asymmetric insets` 四个 Golden 通过；`graphics.dash` 单测覆盖 pattern 规范化、相位、
  周长拟合与虚线切分。
- 偏差：`tests/golden/sdf/dash_border.cpp` 里相位对比用的是像素读数而非基准图；仓库
  的 Golden 机制目前只做统计量与采样点断言，未引入图像基准文件。

### S5.4 布尔鲁棒性与压力

**目标**：把布尔从「能算」推到「不会算错」，并给出性能与内存边界。

**新增/修改文件**

- `tests/unit/graphics/boolean_tests.cpp`（随机与回归用例）
- `tests/perf/boolean_bench.cpp`
- `src/graphics/path_boolean.cpp`（数值与退化处理）

**类/函数**

- 退化输入：零面积轮廓、重复点、完全重合、顶点相接、共线重叠边。
- 自交输入按各自 `FillRule` 解读后再运算。
- 结果缓存命中率与重建成本统计。

**验收**

- 1,000 组随机布尔无自交/丢轮廓；容斥面积恒等式误差 < 0.1%。
- 单次运算 P99 < 2 ms（中等复杂度，千级顶点）。
- 布尔结果既能命中（`contains`）也能绘制（S5.2 回退）。

**状态**：完成（S5.4），性能目标按实测调整

- 求交前加整数包围盒剔除（`WorkEdge` 自带 AABB，`boxesOverlap()` 先比再算）：
  千级顶点的并集从 12.4 s 降到 1.0 s（Debug 测量），512 顶点从 2.8 s 降到 0.2 s，
  64 顶点从 19.9 ms 降到 7.1 ms。剔除只影响尝试哪些边对，切点仍按原规则落表。
- 新增退化用例：边上重复点与共线点不改变结果、零面积操作数是单位元（并集/差集
  保留另一操作数，交集为空）。
- 新增 `tests/perf/boolean_bench.cpp`（`[perf][boolean]`）：标度表（64/128/256/512
  顶点）、UI 规模帧预算、千级上限、缓存命中成本。
- **偏差（记录在案）**：原计划的「千级顶点 P99 < 2 ms」不可达。实测 release 下
  128 顶点（图标/徽标规模）在帧预算内，千级顶点是数百毫秒级；因此预算改为
  「UI 规模守住一帧、千级只守不卡死」，跨帧复用依赖布尔结果缓存。若将来需要
  千级实时布尔，需要换扫描线或 GPU 距离场 CSG，已记入阶段 8 的风险表。

### S5.5 任意图形命中与 BVH

**目标**：把命中原语接到 `Widget`/`Window`，与绘制共用同一几何。

**新增/修改文件**

- `include/jewel/graphics/shape_hit.hpp`、`src/graphics/shape_hit.cpp`
- `src/graphics/bvh.cpp`
- `src/ui/hit_test.cpp`（替换 S3.5 的 AABB 实现）
- `src/ui/widget.cpp`（`hitTestCore` 集成）
- `tests/unit/graphics/hit_test_tests.cpp`、`tests/unit/ui/widget_hit_tests.cpp`

**类/函数**

- `HitPart`、`HitTestOptions`、`HitTestResult`。
- `Widget::hitTest`、`hitTestShape`、`hitTestCore`（`Shape::distance` + 描边容差）。
- 路径/布尔 BVH、变换逆映射、容差。

**验收**

- 矩形/圆角矩形/圆/椭圆/路径/布尔结果命中与绘制一致。
- 裁剪/变换/镜像/容差测试通过。
- 高频鼠标移动无每帧分配/掉帧。

**状态**：完成（S5.5），加速结构按测量推迟

- 新增公开头 `include/jewel/graphics/shape_hit.hpp`：`HitPart` 与
  `hitTestShape(shape, point, tolerance)`——纯几何判定，只依赖 `Shape::distance`；
  内部 `src/ui/hit_test.*` 继续负责控件树遍历（两个同名文件容易混淆，因此公开的
  那个叫 `shape_hit`）。
- `HitTestOptions::tolerance`（DIP）与 `HitTestResult::part`：内部为 `Fill`，内部之外
  但离边界不超过容差为 `Stroke`。没有自定义形状的控件只把容差放宽到矩形边界带，
  避免子控件留白抢走父容器的指针事件。
- `Widget::hitTestCore` 改为调用 `hitTestShape`，命中与绘制因此共用同一份几何；
  细线描边、图标线条第一次能被点中。
- `path.cpp` 抽出 `forEachEdge()`：逐边内层循环不再用 `(i + 1) % size`，命中与
  布尔求值共用同一段遍历。
- 新增 `tests/unit/graphics/shape_hit_tests.cpp`（`graphics.hit`）、控件级用例
  `Hit tolerance and part follow the shape geometry`、以及 `tests/perf/hit_bench.cpp`
  （`perf.hit`）。
- **偏差（记录在案）**：计划的 `src/graphics/bvh.cpp` 未实现。实测 release 下
  千级顶点形状一次命中约 27 µs、图标级约 4 µs，一次指针移动扫过几十个控件仍在一帧
  内；距离场烘焙也不走 `Path::distance`（它按行扫描 + 包围盒排除）。因此按
  「出现常态化的千级顶点形状且命中成为瓶颈」再建均匀网格，触发条件与做法已写入
  设计文档 §5.3。

### S5.6 Clip 任意 `Shape` 裁剪

**目标**：矩形/圆角/圆/路径/布尔结果均可裁剪，命中与绘制共用裁剪几何。

**新增/修改文件**

- `include/jewel/graphics/clip.hpp`、`src/graphics/clip.cpp`
- `src/render/clip.cpp`、`src/render/vulkan/clip_state.cpp`
- `src/render/api/scene.hpp`（场景裁剪从 `optional<Rect>` 放宽到形状）
- `src/ui/widget.cpp`（`clip` 属性）、`src/ui/paint_context.cpp`（`pushClip`）
- `tests/unit/graphics/clip_tests.cpp`、`tests/golden/sdf/clip_shapes.cpp`

**类/函数**

- `Clip`、`ClipRule`、`Clip::bounds/transformed`。
- scissor / 解析 SDF / 路径距离场 / mask 回退；嵌套求交、`Exclude` 挖洞。
- 裁剪命中与绘制共用几何。

**验收**

- 5 类图形裁剪 Golden 通过；AA 无重复边缘。
- 超过 8 层裁剪回退正确。
- 裁剪动画只更新变换，不重建几何。

**状态**：完成（S5.6），实现方式与原计划不同

- 原计划（`graphics/clip.hpp` + 着色器裁剪记录 + 遮罩纹理回退）没有采用。S5.1–S5.2
  落地后，让**裁剪形状与每条指令的几何在 CPU 侧求交**更划算：产物就是普通 `Shape`，
  因此抗锯齿、距离场回退、命中测试全部复用既有路径，"绘制与命中共用裁剪几何"由
  构造保证，渲染层零改动、无 PSO 变体、无第二个纹理槽。
- 改动面：`PaintContext::pushClip(const Rect&)`（只收紧剪刀矩形，供 `clipToBounds`
  使用，避免为每条指令做布尔）、`PaintCommand::scissorOnly`、UI 场景构建里的
  `clippedShape()`（把裁剪形状按条目逆变换搬进局部空间再连续求交）。
- 填充与描边都裁切：描边先把中心线展开成轮廓（`Path::stroked`）再求交，避免线宽被
  拦腰切断；逐边边框仍按剪刀矩形近似（需要把边框带构造成路径，留给后续）。
- `ClipRule::Exclude` 未实现（挖洞可用 `GroupShape` 差集表达）。
- 验收实测：`A shape clip cuts the painted geometry, not just its bounds`（椭圆裁剪
  满幅方块，渲染面积 = π·40²，四角为空、圆心实心）；原有 `clipToBounds` Golden 与
  命中测试全部保持通过。
- **偏差**：裁剪形状做动画时布尔结果缓存会失效；届时需要改走遮罩纹理（已记入
  设计文档 §3.10，与 BVH 的触发条件同类）。

### S5.7 SVG 解析与 VectorImage

**目标**：自研 SVG 渲染器（静态子集），解析结果直接落在既有几何家族上。

**新增/修改文件**

- `include/jewel/graphics/svg_image.hpp`
- `src/graphics/svg_parser.cpp`、`svg_document.cpp`、`svg_style.cpp`
- `include/jewel/ui/controls/vector_image.hpp`、`src/ui/controls/vector_image.cpp`
- `tests/unit/graphics/svg_tests.cpp`、`tests/golden/svg/basic_icons.cpp`

**类/函数**

- `SvgDocument`、`SvgNode`、`SvgPalette`。
- 图元映射：`path` → `PathShape::parse`；`rect` → `BoxShape`；`circle`/`ellipse` →
  `EllipseShape`；`line`/`polyline`/`polygon` → `PolygonShape`/`PathShape`。
- 渐变 → `GradientBrush`；`clipPath` → `Clip`；`mask` → 遮罩层。
- `VectorImage`：tint/stretch、主题换色、缓存。
- 安全：禁用脚本/外部实体/外部 URL，数值 NaN/Inf 检查。

**验收**

- 图标 16–1024px 清晰；`currentColor`/主题切换正确。
- `<clipPath>` 映射为 `Clip`；`<mask>` 映射为遮罩层。
- 解析失败返回 `Result`，不抛异常到 UI。

**状态**：完成（S5.7），文件名与支持范围与原计划有出入

- 公开接口落在 `include/jewel/graphics/svg_document.hpp`（计划里写的是 `svg_image.hpp`）：
  `SvgDocument::parse()` 返回 `Result<SvgDocument>`，非法输入只产生 `warnings` 与空文档，
  不向 UI 抛异常；`SvgItem`/`SvgShape` 把解析结果摊平成“几何 + 画刷 + 裁剪 + 不透明度”，
  `toShapes(palette)` 是唯一消费入口。样式级联留在 `svg_parser.cpp` 内部，没有单独的
  `svg_style.cpp`。
- 图元映射：`path`/`line`/`polyline`/`polygon` → `PathShape::parse`（相对命令与平滑曲线由
  解析器展开），`rect` → `BoxShape`（含 `rx`/`ry`），`circle`/`ellipse` → `EllipseShape`。
  支持 `transform`、`viewBox`/`preserveAspectRatio`、`opacity`/`fill-opacity`/
  `stroke-opacity`、`currentColor`、`fill-rule`/`clip-rule`、`stroke-dasharray`。
- 渐变：`linearGradient`/`radialGradient` 编译成 `LinearGradientBrush`/`RadialGradientBrush`。
  `objectBoundingBox`（默认）保持 0..1 归一化坐标；`userSpaceOnUse` 按元素包围盒归一化，
  `gradientTransform` 随之共轭变换，否则用户空间的旋转会在画刷里走形。
- `clipPath` 编译成 `Shape`（`<g clip-path>` 继承到子元素；`objectBoundingBox` 按被引用
  元素的包围盒展开），绘制时走 S5.6 的任意形状裁剪，因此裁剪几何与命中共用一份。
- `VectorImage`（`include/jewel/ui/controls/vector_image.hpp`）：`Document`/`Palette`/
  `Tint`/`Stretch` 四个 `PropertyDescriptor`；几何按 (document, palette) 缓存，乘色只在绘制期
  发生，换主题色不会重算几何。
- 顺带修掉一个通用缺陷：`StrokeStyle` 的默认宽度是 1，没有 `stroke` 的元素若原样沿用
  就会给每个图标描一圈黑边，`toShapes()` 因此把无描边元素的宽度显式清零。
- 未实现（记录在案）：`<mask>`、`<pattern>`、`<use>`/`<symbol>`、渐变 `href` 继承、
  组级 `objectBoundingBox` 裁剪（只取叶子元素包围盒）、`<text>`。计划里把 `<mask>`
  写作“映射为遮罩层”，那需要离屏图层，并入 S6.4 的图层工作。
- 验收实测：`svg_tests.cpp`（13 例 115 断言）覆盖词法、长度、变换、图元、渐变与
  `clipPath`；`golden.svg` 四例（`currentColor`、渐变、`clipPath`、tint）在 128×128
  目标上通过，`golden-out` 中的位图逐张核对过。

---

## 阶段 6：动画、状态机与效果（M5）

### S6.1 Easing、Tween、Keyframes、Group

**目标**：动画时间线与组合。

**新增/修改文件**

- `include/jewel/animation/easing.hpp`
- `include/jewel/animation/timeline.hpp`
- `include/jewel/animation/tween.hpp`
- `include/jewel/animation/keyframes.hpp`
- `include/jewel/animation/group.hpp`
- `src/animation/easing.cpp`
- `src/animation/timeline.cpp`
- `src/animation/group.cpp`
- `tests/unit/animation/timeline_tests.cpp`

**类/函数**

- `Easing`（linear/quad/cubic/bezier/spring 预留）。
- `Timeline`：采样、时长、延迟、fill。
- `tween`、`keyframes`、`parallel`、`sequence`、`stagger`。
- 组合嵌套、时间缩放、可重复采样。

**验收**

- 并行/串行/关键帧组可嵌套；时间边界正确。
- 动画采样无每帧分配；确定性测试通过。

**状态**：完成（S6.1），按"时间模型 + 值级时间函数 + 时间树"三层落地

- `easing.hpp`/`easing.cpp`：`jewel::anim::Easing` 有两种形状——三次贝塞尔（端点固定，
  控制点 x 截断到 0..1、y 可越界表回弹）与阻尼弹簧（按 `t = 1` 的落点归一化，末值一定等于
  目标）。求值用 32 步定长二分，同一进度在任何机器上都得到同一个值，非法参数退化成线性。
  具名曲线是命名空间常量（`anim::OutCubic`、`anim::InBack` 等）而不是类内成员：
  C++ 无法在类内定义自身类型的 `static constexpr` 成员，`Easing::OutCubic` 的写法在
  C++20 里写不出来。设计包里的 `jewel::style::Easing` 是同一组控制点的 token 形式，用
  `anim::Easing{token.x1, token.y1, token.x2, token.y2}` 一行转换，不需要第二套曲线类型。
- `timeline.hpp`/`timeline.cpp`：`Duration`（纳秒）、`Repeat`（`once`/`count`/`forever`）、
  `FillMode`、`PlaybackDirection`、`TimelineSample` 与 `Timeline`。阶段判定全部走整数纳秒，
  因为 `0.3 - 0.1 < 0.2` 会让"刚好结束"的采样落回活动期、少一次完成；`activeDuration` 与
  `totalDuration` 溢出时饱和而不是回绕，零长周期即使无限重复也仍然是零。
- `tween.hpp`/`keyframes.hpp`：值级时间函数 `Tween<T, Interpolator>` 与
  `Keyframes<T, Interpolator>`。插值规则来自 `Lerp<T>` 或显式函子（颜色、变换这类插值在
  S6.2 里用自己的函子，动画模块因此不依赖图形模块）；进度先截断到 0..1 再过缓动，关键帧
  按时间稳定排序、同一时刻取靠后的一帧、首末帧之外不外推。
- `group.hpp`/`group.cpp`：`Animation` 是不可变时间树——叶子是时间线 + 缓动 + 进度回调，
  组是子节点 + 起点偏移，循环是时间折回。`parallel`/`sequence`/`stagger`/`forever` 可以
  任意嵌套；`animate(timeline, easing, sink)` 与 `animate(sampler, sink)` 是两个叶子入口，
  S6.2 的属性目标直接复用后者。循环、填充与方向都在叶子自己的时间线上生效，组只分配时间。
- 验收实测：`tests/unit/animation/timeline_tests.cpp` 与 `group_tests.cpp` 共 29 例 342 断言，
  `anim.easing`/`anim.timeline`/`anim.tween`/`anim.keyframes`/`anim.group` 五组通过。采样用
  "记录器"回调核对时间分配，并验证 41 次连续采样期间容器容量不变（采样不分配）、同一时间点
  重复采样序列完全一致（确定性）。
- 未做（按计划属 S6.2）：`PropertyTarget`/`BrushTarget`/`AnimationHandle`/`AnimationOptions`
  与由调度器推进的时钟。`FillMode`/`Repeat`/`PlaybackDirection` 已按 S6.2 的需要定义在
  `timeline.hpp`，`options.hpp` 只需引用，不再重复定义。

### S6.2 PropertyTarget、BrushTarget、AnimationHandle

**目标**：类型安全动画目标与完整播放控制。

**新增/修改文件**

- `include/jewel/animation/property_target.hpp`
- `include/jewel/animation/brush_target.hpp`
- `include/jewel/animation/animation_handle.hpp`
- `include/jewel/animation/options.hpp`
- `src/animation/animation_handle.cpp`
- `src/animation/brush_target.cpp`
- `tests/unit/animation/target_tests.cpp`
- `samples/animation_showcase.cpp`

**类/函数**

- `PropertyTarget<T>`：`card[Widget::Opacity]`。
- `BrushTarget`：transform/opacity/color/tint/stopOffset/stopColor/blurRadius/noiseOpacity。
- `AnimationHandle`：play/pause/resume/stop/cancel/finish/reverse/seek/setRate/setRepeat/setDirection/state/currentTime/onCompleted/onStopped/onIteration。
- `Repeat`（`times`/`once`/`forever`）、`PlaybackDirection`、`FillMode`、`AnimationOptions`。

**验收**

- 启动/暂停/停止/取消/完成/反向/跳转/有限/无限循环全部测试。
- Brush 渐变/stop 子通道可循环，流动光效不重建控件。
- 替换动画时旧 handle 收到取消原因。

**状态**：完成（S6.2），目标用回调解耦、播放状态归句柄

- `PropertyTarget<T>`（`property_target.hpp`）只持有“读当前值 / 写新值”两个回调与一个
  `ChannelId`，因此动画模块不需要认识控件与属性键；`Widget::operator[]` 与
  `propertyTarget()` 用一行把属性键包成目标。`sub()` 派生出的子通道每次写入都“读回整个
  值、打补丁、整体写回”，多个子通道同时动画不会互相覆盖。动画写入走属性键的写入路径
  （失效照常发生），但不触发观察者通知：动画每帧都在写，让绑定与模板跟着抖动没有意义。
- `BrushTarget`（`brush_target.hpp` + `.cpp`）：transform/opacity/color/tint/
  gradientStart/gradientEnd/stopColor(i)/stopOffset(i)/blurRadius/noiseOpacity 十个子通道，
  每个子通道有独立的通道身份。当前画刷类型不支持某个子通道时写入是 no-op，并在第一次写入
  时记录一条警告（不刷屏）。为了让“写绝对值”成为可能，`Brush` 补了 `brushTransform()`、
  `withTransform()` 与 `withOpacityValue()`——`withOpacity()` 是乘数，反复写入会累积误差，
  也无法从 0 恢复到 1。
- `options.hpp`：`AnimationOptions`（autoStart/fill/repeat/direction/playbackRate/
  pauseWhenHidden）。`FillMode`/`Repeat`/`PlaybackDirection`
  沿用 S6.1 的 `timeline.hpp`，没有第二套定义。
- 插值规则回归值的类别（补做）：`Step<T>` 表达非连续值（保持起点值到进度 1，关键帧上就是
  跳转），`IsDiscreteValue<T>` 让值类型自己声明类别（枚举与 `bool` 默认成立，其它离散类型
  特化即可），`DefaultInterpolator<T>` 据此在 `Lerp<T>`/`Step<T>` 之间选，`Tween`/`Keyframes`
  的缺省模板参数改用它。组合值补了 `Lerp<Thickness>`、`Lerp<CornerRadii>`、
  `Lerp<CornerSmoothing>`——它们没有算术运算符，泛型 `Lerp` 根本编译不过。同时删掉
  `BrushInterpolation` 与 `AnimationOptions::brush`：那是"运行期选插值方式"的开关，与"插值
  属于值"直接冲突，而且从未被播放路径读取（`Lerp<Brush>` 自己处理同类型插值/跨类型离散，
  纯离散用 `Tween<Brush, Step<Brush>>` 显式表达）。
- `animation_handle.hpp` + `.cpp`（含内部 `playback.hpp`）：`PlayState`、`StopReason` 与
  `AnimationHandle` 的 play/pause/resume/stop/cancel/finish/reverse/seek/setPlaybackRate/
  setRepeat/setDirection/state/currentTime/currentIteration/onCompleted/onStopped/
  onIteration。句柄拷贝即共享同一次播放；`stop()` 按填充方式回到动画起点值或创建时的原值，
  `cancel()` 只停不回退，`finish()` 跳终点并触发完成回调；反向播放用负速率或 `reverse()`
  表达，负速率走到起点即完成。
- `scheduler.hpp` + `.cpp`：`AnimationScheduler` 登记句柄、推进时间、处理替换。句柄是播放
  状态的唯一所有者，调度器只存弱引用，因此用户丢弃句柄后播放随之停止并在下一次推进时清理；
  同一通道（含整属性与子通道的冲突规则）上的新动画会让旧句柄收到
  `onStopped(StopReason::Replaced)`，且不回退取值。
- 为了让动画结束精确落在终点，`Animation` 补了 `sampleFinal()`（忽略叶子的填充判断），
  并新增 `restore()` 与 `channels()`；`animate()` 相应增加 `restore`/`channel` 两个可选参数。
- 验收实测：`tests/unit/animation/target_tests.cpp`（属性目标、子通道、画刷子通道、整刷
  插值）与 `handle_tests.cpp`（状态机、回调、替换、调度器推进、确定性）共 28 例 205 断言，
  `anim.target`/`anim.handle` 两组通过；`samples/animation_showcase` 用并行组同时驱动不透明度
  与渐变的停靠点，演示了替换与 `finish()`。
- 未做（按计划属后续阶段）：`Widget::animate()` 与 `Application` 的帧驱动（S6.5 的合成器
  通道会把 `FrameClock` 的时间差交给 `advance()`），`pauseWhenHidden` 的可见性来源，
  跨类型画刷的交叉淡化（需要材质层同时持有两张画刷）。整刷动画的 `Lerp<Brush>`
  已在同类型之间逐字段插值，跨类型按离散切换；纯离散切换用 `Tween<Brush, Step<Brush>>`。


### S6.3 状态机

**目标**：控件内状态机与动画/事件协作。

**新增/修改文件**

- `include/jewel/ui/state_machine.hpp`
- `src/ui/state_machine.cpp`
- `tests/unit/ui/state_machine_tests.cpp`
- `samples/state_machine/main.cpp`

**类/函数**

- `StateMachine`、`State`、`Transition`、`send`、`currentState`。
- 并发 `send` 顺序、进入/退出动作、动画触发。
- 与控件生命周期/禁用/卸载集成。

**验收**

- 并发 send 顺序确定，无丢失转移。
- 状态机卸载时取消动画/绑定，无泄漏。
- 非法转移可诊断。

**状态**：完成（S6.3）：转移表、确定性队列与卸载清理

- `include/jewel/ui/state_machine.hpp` + `src/ui/state_machine.cpp`：
  `StateMachine<TState, TSignal>`（状态与信号都必须是枚举）由
  `StateMachine<...>::builder(initial)` 声明、`build()` 产出**不可变**转移表；转移用
  `on(from, signal, to)` 声明，带守卫的同名重载按声明顺序取第一条守卫通过的。`State<TState>`
  把状态值与进入/退出动作打包（`.state(State<Phase>(...).onEnter(...))`），也可以直接用
  `onEnter`/`onExit` 追加；`Transition<TState, TSignal>` 是观察者收到的 `from/to/signal`。
- 执行顺序固定：旧状态退出动作 → 写入状态（`stateProperty()` 同步通知订阅者）→ 新状态进入
  动作 → `onTransition` 观察者。自转移（`to == from`）照样重跑退出/进入动作，但状态值没变，
  属性不通知；初始状态不执行进入动作。守卫在**处理时**求值，排队期间状态变化时后面的信号
  看到的是最新状态。
- 线程模型：`send()` 可在任意线程调用。非模板内核 `detail::StateMachineCore` 用互斥量保护
  的 `std::deque` 存待处理信号，同一时刻只有一次抽取在跑（`scheduled_`），跨线程 `send()`
  只投递一次抽取任务，所以"入队顺序 = 处理顺序"；一条信号处理期间产生的信号（进入/退出
  动作、观察者、属性订阅者里再 `send()`）排到队尾，等当前转移收尾后继续，级联次序确定。
  绑定了 `Dispatcher` 时抽取发生在该线程，未绑定时在调用线程就地处理。与线程、动画、销毁
  相关的工作都放在 `.cpp` 的非模板核心里，模板部分只保留转移表与回调。
- 诊断：未处理信号按 `UnhandledPolicy`（`Ignore`/`Log`/`Assert`，默认 `Log`）处理，
  `Assert` 在发布构建退化为记日志；`unhandledCount()` 累计数量，`canSend()` 预测某条信号
  当前能否被接受（同样求值守卫，但不入队）。
- 生命周期：`dispose()`（析构等价）丢弃待处理信号、用 `cancel()` 取消本机启动的动画、按
  注册逆序执行 `onDispose()` 钩子；已经投递到调度器的抽取任务随后变成空操作。`attachScheduler()`
  + `play()` 让进入动作里启动的动画归状态机所有，卸载时一并回收，对应"卸载时取消动画/绑定"。
- 验证实测：`tests/unit/ui/state_machine_tests.cpp` 18 例 117 断言，CTest 组 `ui.statemachine`；
  用真实 `Dispatcher` + 工作线程验证跨线程次序、无丢失、销毁后不再应用，`samples/state_machine`
  用 `runPending()`/`advance()` 单步演示状态、动画与销毁。
- 未完成（后续阶段）：层级状态（`CompositeState` 与事件冒泡）、浅/深历史；
  `Component::onUnmounted()` 到 `dispose()` 的自动接入（当前由应用代码显式调用）；
  带原因的动画停止（`StopReason::OwnerUnmounted` 目前没有公共入口，`dispose()` 用 `cancel()`
  时回调收到的是 `StopReason::User`）。

**已完成（外观状态组，`VisualStateManager`）**

- 每组一个**枚举**、组名是字符串：`StateGroupDecl<Common>("CommonStates", Common::Normal)`
  声明组、初始状态、逐状态进入/退出动作与诊断名；一个枚举类型只对应一个组，组间并行、组内
  互斥。枚举本身就是状态表，因此没有拼错状态名的可能，自定义控件也不用改任何共享类型。
- **主动触发**：`goToState(Common::Pressed)` 直接切换，没有 `(from, signal) → to` 转移表、没有
  守卫；切到当前状态是空操作。没有对应组时返回 `false` 并计入 `unhandledCount()`（按
  `unhandled()` 策略记录日志）。
- **事件链条**：`goToState()` 入队 → 旧状态退出动作 → 写入 → 新状态进入动作 → `onChange` 宿主
  通知 → 订阅者。`subscribe<Common>(fn(from, to))` 收到枚举；`subscribe(fn(StateChange))` 收到
  诊断名。订阅里启动动画、请求重绘、通知业务层都由调用方决定。
- **状态不是可绑定属性**：`currentState<Common>()` 是一次读取（组表不可变、当前值是一个原子
  整数，任意线程可读）；需要响应变化就订阅，需要暴露给界面就自己建 `Property`。
- 线程与生命周期复用 `StateMachine` 的队列内核：`goToState()` 可在任意线程调用，绑定
  `Dispatcher` 时在归属线程处理；`dispose()` 丢弃待处理切换、取消本机动画、执行销毁钩子。
- 验证实测：`tests/unit/ui/visual_states_tests.cpp` 8 例 58 断言（组/枚举定位、独立演进、
  进入/退出顺序、逐组订阅与撤销、订阅驱动动画、工作线程只入队、销毁、移动后失效）；
  `samples/state_machine` 打印三组状态随切换逐个变化。

**设计取舍（与先前方案的对比）**

- 先前的 `ParallelStateMachine` 把所有组压进**一个共享枚举**，加一组就要改共享类型——问题不在
  枚举，而在"共享"。现在每组自带枚举，类型安全且互不影响；它已被 `VisualStateManager` 取代。
- 组名保留字符串：它只用于诊断与外部工具，运行期定位靠枚举类型，因此拼错组名只会少一次切换
  并被记录，不会静默改错状态。
- 汇合条件的语义由"框架内建 `join`"改为"订阅者自己判断"：订阅收到 `(from, to)` 后组合多个组
  的条件更灵活，也不需要框架为它维护边沿状态。

### S6.4 图层、模糊、亚克力、阴影、状态层

**目标**：效果与合成路径。

**新增/修改文件**

- `src/render/layer.cpp`
- `src/render/blur.cpp`
- `src/render/acrylic.cpp`
- `src/render/backdrop.cpp`
- `src/render/shadow.cpp`
- `src/render/state_layer.cpp`
- `shaders/blur.hlsl`
- `tests/golden/effects/layer_blur.cpp`
- `tests/golden/effects/acrylic.cpp`
- `tests/perf/effects.cpp`

**类/函数**

- `Layer`、`LayerBegin/End`、离屏附件、缓存键。
- 高斯金字塔、背景捕获、噪点、亚克力。
- SDF 阴影、涟漪预留（交互反馈由控件自备，框架不提供状态层）。
- 背景缓存与脏区。

**验收**

- 1 层亚克力 4K 60fps；静止缓存命中 >90%。
- 图层嵌套/裁剪/透明度/模糊顺序正确。
- 系统 Mica/Acrylic 在 S7.1 接入。

**状态**：进行中（第六步完成：模糊降采样金字塔 + 区域捕获；亚克力参数接线、嵌套图层离屏合成、模糊画刷与亚克力、SDF 阴影、顶层图层合成、模糊与形状遮罩已完成）

- 第六步（模糊性能）已落地：
  - 背景捕获只拷贝组区域外扩 3σ 的那一块（`vkCmdCopyImage` 子矩形），三遍模糊也都按
    同一矩形裁剪：代价随画刷面积而不是窗口面积增长。
  - 模糊改在**半分辨率**上做：降采样 → 水平 → 垂直，σ 与核支撑按半分辨率像素计，
    结果由合成遍双线性放大。图层目标因此有 3 张半分辨率纹理，描述符集扩到每组 5 个。
  - 验证：`samples/effects_showcase` 面板区域与全分辨率版本逐通道平均差 0.23 灰阶；
    Debug 84/84、`golden.effects` 17 例 156 断言通过，无验证层报错（半分辨率纹理的
    创建/销毁已纳入 `destroyComposeResources`）。

- 第五步（亚克力参数接线）已落地：
  - `SceneLayer`/`LayerSpan` 新增 `luminosity`（-1..1）、`saturation`（0..N）、`edge`；
    UI 场景构建器从 `AcrylicBrush`/`BlurBrush` 传入。
  - 着色器 `PSComposePremultiplied` 在铺模糊背景时做修正：还原直通色 → gamma 空间求亮度
    → 按 `saturation` 插值 + 按 `luminosity` 向白/黑插值；tint 仍由组内纯色形状叠加。
  - `EdgeMode` 映射到三个采样器（Clamp/Mirror/Wrap），随图层写入描述符集。
  - 验证：`golden.effects` 的 "Acrylic saturation and luminosity adjust the blurred
    backdrop"（去饱和后三通道相等、+0.4 明度更亮、面板外不受影响）与 `paint_tests`
    的场景字段断言；`samples/effects_showcase` 的亚克力面板改用 `saturation 0.7`、
    `luminosity 0.06`，与旁边未修正的 `BlurBrush` 面板形成对照。

- 第四步（嵌套图层离屏合成）已落地：
  - 渲染侧：`recordScene()` 改为调用 `recordLayerContent(parent, begin, end, target)`，
    递归地把子组合成进父组纹理；离屏纹理按 (飞行帧槽, 嵌套深度) 复用，描述符集按图层
    序号分配（同一命令缓冲里被引用过的集合不能再写），上限为深度 8 层、每帧 64 组。
    图层纹理因此声明 `VK_IMAGE_USAGE_TRANSFER_SRC_BIT`——嵌套的背景模糊要从父组纹理
    拷贝背景。
  - UI 侧：组的不透明度不再折进条目，只有被上限拒绝的组才用 `foldedOpacity` 折进条目。
  - 字形：批次带 `includeGlyphs` 开关，只在顶层内容的收尾调用整批绘制一次，避免被
    图层区间重复或截断。
  - 验证：`tests/golden/effects/blur_brush.cpp` 的 "A blur brush inside an opacity group
    still blurs"（组内条纹被模糊 + 组透明度生效）、`paint_tests` 的组层嵌套与深度上限
    用例；`samples/effects_showcase` 增加"嵌套组内模糊"演示。

- 第二步已落地：
  - 场景侧：`BuiltScene::layers` 记录每个组的实例区间/深度/不透明度/模糊半径，
    `BatchKey` 增加 `layer` 使图层边界必然切断批次。
  - 渲染侧：`src/render/vulkan/layer.cpp` 新增离屏图层目标（按飞行帧槽缓存）、合成管线
    （`shaders/effects.hlsl`，全屏三角形 + `PSCompose`）与描述符集；`recordScene()` 把
    顶层组的实例区间渲染到离屏纹理再按 `opacity` 合成回父目标，父目标用
    `resumeColorTarget()` 以 `LOAD` 重新打开。
  - UI 侧：最外层组的不透明度不再折进条目（`foldedOpacity()`）；第四步把嵌套组也改成
    离屏合成后，这条只剩"被上限拒绝的组"在用。
- 验证实测：`tests/golden/effects/layer_opacity.cpp` 三条用例（组内 50% 淡化、合成在
  已有内容之上、不透明组与直接绘制逐像素一致），CTest 组 `golden.effects`；
  另有 `paint_tests` 的实例跨度用例与组不透明度期望更新。
- 第二步待做：`blurRadius` 的类高斯模糊（预乘模糊两遍 + `PSComposePremultiplied`）、
  亚克力/背景回采样、逐组裁剪（以上均已落地，见后文各步）；`tests/perf/effects.cpp` 与
  4K 预算已在第六步补齐。

- 第二步已落地（场景侧）：`buildScene()` 把每个 `SceneLayer` 的条目区间换算成实例区间，
  新增 `render::LayerSpan`（`firstInstance`/`instanceCount`/`depth`/`opacity`/`blurRadius`）
  与 `BuiltScene::layers`；`BatchKey` 增加 `layer`，图层边界必然切断批次，画面逐像素不变。
  验证：`tests/unit/ui/paint_tests.cpp` 的 "Scene layers map onto instance spans"。
- 第二步待做（渲染侧）：离屏附件（按帧槽复用的全尺寸颜色纹理）、合成管线
  （`shaders/effects.hlsl`、直通/预乘两种混合）、可分离高斯模糊、亚克力回采样，
  以及 `tests/golden/effects/layer_blur.cpp`、`tests/perf/effects.cpp` 与 4K 预算。

- 第二步（渲染侧）已落地：`src/render/vulkan/layer.cpp` 按飞行帧槽缓存全尺寸图层纹理，
  `shaders/effects.hlsl` 提供 `VSMain`/`PSBlur`/`PSCompose`/`PSComposePremultiplied`；
  `compositeLayer()` 把顶层组的实例区间渲染到离屏纹理，需要时做两遍可分离高斯
  （σ = 半径、支撑 3σ、最多 24 点），再按预乘 alpha 合成回父目标（`ONE /
  ONE_MINUS_SRC_ALPHA`，避免半透明内容被二次乘 alpha）。
- 第三步（模糊画刷）已落地：`BlurBrush`/`AcrylicBrush` 在 `src/ui/scene_builder.cpp` 里
  编译成背景模糊组——`captureBackdrop()` 拷贝父目标、`blurTexture()` 模糊、组内再铺
  亚克力 tint；`AcrylicBrush` 的噪点在合成遍按 `noiseOpacity` 程序化生成。
- 裁剪形状遮罩已落地：`SceneLayer::clipShape` 由构建器解析成 `ClipMaskKind::Box`
  （四角半径）/`Ellipse`（解析 SDF）/`Sdf`（`pathSdfFor()` 烘焙的路径距离场贴图），
  `effects.hlsl::MaskCoverage()` 在合成时乘进整组，模糊不会溢出圆角或任意路径裁剪。
- `Widget::blur(radius)` 是控件本体的公开入口：`paintWidget()` 把整个子树包进一个
  带 `blurRadius` 的合成组，裁剪（`clipToBounds` + `Widget::clip(shape)`）在组之前
  打开，模糊因此被限制在控件的裁剪形状内。
- 验证实测：`golden.effects` 现为 17 例 156 断言（阴影 3、图层模糊 3、图层不透明度 4、
  模糊画刷/亚克力 6，含"嵌套组内模糊"与"去饱和/明度"），其中
  `tests/golden/effects/blur_brush.cpp` 走完整链路（控件 → 场景 → 背景捕获 → 模糊 →
  形状遮罩 → 合成）并断言圆角外不被模糊；`samples/effects_showcase` 是同一条路径的
  窗口演示，含嵌套组内的模糊画刷。
- 性能预算（`tests/perf/effects.cpp`，`perf.timing`）：4K 离屏目标上分三档测量——
  只有全屏铺底 1.0–1.4 ms、加 1600 个圆角方块 2.6–3.3 ms、再加两块玻璃面板
  4.9–10.6 ms（40 帧平均，含 GPU 频率抖动）。玻璃的附加代价约 2–8 ms，断言只放在
  release，预算 6 ms / 14 ms。
- 仍未完成：静态背景模糊缓存与脏区判定（实测显示 4K 玻璃帧仍在 60 fps 预算内，
  是否值得引入脏区追踪见后续决策）。

- `include/jewel/graphics/shadow_style.hpp`：`ShadowStyle`（颜色、`blurRadius`、`offset`，
  长度单位 DIP），`isEmpty()` 以颜色 alpha 判断。
- `PaintContext::drawShadow(shape, shadow)` + `PaintCommandKind::Shadow`：阴影是一条独立的
  绘制指令，损伤区域按过渡半径外扩、按偏移平移；全透明样式不记录。
- `Control::ShadowProperty` + `Control::shadow()`，`Border::paint()` 先画阴影再画背景；
  `ShadowStyle` 同时进入 `render::ShapeItem`，由场景构建器转成 `ShapePaint::Shadow` 实例：
  颜色折进纯色画刷，过渡半径走 `stroke.x`，偏移叠加到实例平移上。
- `shaders/ui.hlsl`：`PAINT_KIND == 3` 时顶点着色器按 `blur / minScale` 扩张四边形，片元
  着色器用距离场算覆盖率 `(1 - d / r)²`。不用离屏模糊，成本与半径无关。
- 验证实测：`tests/unit/ui/paint_tests.cpp` 两条用例覆盖指令记录与场景映射；
  `tests/golden/effects/shadow.cpp`（新 CTest 组 `golden.effects`）在真实设备上验证内部
  实心、边缘外单调衰减、`t = 0.5` 处约 0.25、超出半径归零、偏移整体搬家。
- 未完成（S6.4 第二步）：`SceneLayer` 离屏合成、类高斯模糊管线、亚克力/背景模糊回采样、
  4K 预算验证——均已在前几步补齐，见 S6.4 正文；elevation 令牌到 `ShadowStyle` 的映射
  也已完成：`Control::elevation(ElevationLevel)` → `ElevationStyle::toShadow()`。

### S6.5 合成器动画通道

**目标**：动画在 UI 卡顿时仍由渲染线程保持流畅。

**新增/修改文件**

- `src/ui/render_service.cpp`
- `src/ui/window.cpp`
- `src/ui/widget.cpp`、`src/ui/widget_internal.hpp`
- `src/platform/api/window.hpp`、`src/platform/api/input.hpp`
- `src/platform/win32/win32_window.cpp`
- `tests/unit/ui/control_state_tests.cpp`

**类/函数**

- 提交与呈现解耦：`RenderService::submitScene()` 只换表面上的场景，`renderOnce()` 保留给首帧与 resize。
- 帧请求：`IWindow::requestFrame()` + `IInputSink::onFrameTick()`，渲染线程呈现后回头要下一帧。
- 脏标记：`Widget::bumpPropertyVersion()` 沿 `parent()` 置根上的"树已变化"位。
- `AnimationChannelTable` 仍为空，逐条目合成属性动画留待后续。

**已完成**

- **UI 线程不再被呈现阻塞**：`present()` 只构建场景并异步提交，`renderOnce()` 只在首帧与
  resize 时用于"这一帧必须已经上屏"。
- **节拍来自呈现本身**：渲染线程每呈现完一帧就向窗口请求下一帧，窗口还有过渡才继续产帧，
  跑完就停。没有定时器，也没有写死的刷新率。
- **没有变化的输入不产帧**：控件树的任何视觉变更会在根上置位，窗口取不到标记就直接返回，
  鼠标在控件内部移动因此不再挤占动画的帧。
- **交互反馈留在控件层**：渲染层不存任何动画数据（早先试过的 `CompositedOpacity` 通道已删除）。
  框架也不再提供"状态层"这个通用物——没有 `StateLayer` 类型、没有主题 token、没有
  `Control::stateLayerOpacity()`；hover/pressed 画什么由各控件自己决定（设计参考值留在分册
  08 §5.5）。框架只保留无障碍需要的焦点环。

**验证**

- `ui.controlstate`：过渡值随采样时钟单调推进，终点落在主题 token；状态层在场景里就是一条
  普通填充（不透明度在画刷颜色上，条目不透明度为 1），且收尾那一帧之后不再要求下一帧。
  ——*该用例随"状态层不再作为通用物"一并删除（见下方注记）：框架不再替控件记过渡状态，
  同样的画法将来由控件自己实现、由控件自己的用例覆盖。*
- 运行期探针（Release，`control_gallery`）：一次悬停产生 8 帧，链路是
  `render present → tick → present(dirty=1) → 画出的 alpha 单调上升`；过渡结束后只剩
  `present(dirty=0)`（输入事件被脏标记挡住）。空闲 CPU 约 0.5% 单核。
- **注记（后续决定）**：状态层被判定为"单一控件的私有绘制细节被做成了通用物"——`StateLayer`
  enum、`StateLayerTokens`、`Theme::stateLayerOpacity()`、`Control::stateLayerOpacity()` /
  `updateStateLayerTarget()` / `isStateLayerAnimating()`、`detail` 的全局"过渡中控件"登记表与
  `advanceControlAnimations()` 全部删除。控件改为读 `isPointerOver()` / `isPressed()` /
  `isFocused()` 自己画；逐个控件的交互细节在后续单独打磨。

**后续修复：帧请求的跨线程合并（`c148f17` 之后的实测发现）**

- `IWindow::requestFrame()` 会被 UI 线程与渲染线程同时调用。原实现在**投递之后**才置
  `frameRequested_`，消息处理函数会先清位，于是"投递 → 清位 → 置位"的乱序会把标记永久卡在
  `true`：之后所有帧请求都被当成重复请求丢弃，泵停摆，窗口停在旧内容直到另一条强制路径重排。
  这正是"拖动一会儿之后不跟手、最后一起重排"的根因。
- 现在标记是 `std::atomic<bool>`，`requestFrame()` 用 `exchange(true)` **先置位再投递**，投递
  失败再复位；消息处理函数负责清位。实测同一段脚本：修复前 120 次 `WM_SIZE` 只产生 1 次布局，
  修复后 121 次布局（每次尺寸变化都重排）、354 次帧节拍。

**场景重建开销（动画帧的实测与优化）**

- 新增 `tests/perf/scene_bench.cpp`：200 个卡片（≈ 800 节点 / 400 条指令）上模拟"只有一个
  控件的显示列表过期"的动画帧。分段实测（release）：树遍历 0.010 ms、拼接没变过的子树
  0.12 ms、`render::buildScene()` 0.06 ms。
- 第一步（`14b907c`）：压平显示列表的成本几乎全是**记录器逐条增长**——同样的 400 条指令，
  预先 `reserve` 复制 0.04 ms，按需增长要 0.34 ms；`paintCommandEstimate()` + 一次预留 +
  默认不累计脏区，把整帧从 1.22 ms 降到 0.45–0.65 ms。
- 第二步（增量场景）：控件树**直接解释成场景**，不再先录成扁平显示列表；按子树缓存场景片段
  （条目、字形 run、图集页快照），环境一致且没变过的子树整段拼接。整帧因此降到
  **0.21–0.27 ms**。
- 第三步（块共享）：场景的条目与字形 run 换成「不可变块 + 可变尾部」（`render::BlockList`），
  拼接只剩指针复制，复用的条目不再逐条搬动。整帧降到 **0.036–0.052 ms**——相对最初 1.22 ms
  约 25–30 倍，UI 线程上的场景重建已经不再是这一帧的主要成本（渲染线程的 `buildScene()`
  0.06–0.07 ms 反而更大）。
- 第四步（脏区链路）：树路径上每条绘制指令把自己的包围盒 ∖ 当前裁剪并入 `scene.damage`，
  同时记进所有正在构建的片段（`paintedBounds`）；被拼接复用的子片段不经过解释器，所以拼接时
  还要把它的范围补进正在构建的祖先。片段重建时先计入旧 `paintedBounds`，"被移除的控件"因此
  由祖先片段的重建覆盖，不需要单独清扫（清扫会去读可能已经悬空的控件指针——Release 侥幸不崩，
  Debug 直接段错误）。缓存条目改按最后一次使用的帧号淘汰。实测（Release，200 卡片）整帧
  0.038 ms，脏区只多约 0.005 ms；没有视觉变化的帧脏区为空集。
- 等价性：`tests/unit/ui/scene_cache_tests.cpp` 每个用例都拿一个从未构建过的合成器当预言机，
  比较场景指纹（重绘、换视口、增删控件、文本变化、组不透明度、旋转、裁剪）；另有专门的脏区
  用例（idle 空集、重绘覆盖真正画出来的矩形、移除控件覆盖旧像素）。

**剩余债务**

- 脏区已在 UI 层算准，渲染端也接上了（03 §3.1）：常驻场景纹理 + `loadOp=LOAD` + 剪刀矩形 +
  整块拷贝到交换链；脏区分散时分趟绘制，避免一个并集剪刀把中间区域一起重画。含模糊合成组的
  帧仍整屏重绘。
- 渲染线程仍整帧 `buildScene()` 并整帧重传实例，而且这一段的成本**超线性**：实测（release）
  500 条目 0.073 ms、8000 条目 3.66 ms（每千条目 146 → 457 µs，`[perf][scene]` 的
  "Flattening stays proportional to the item count" 在盯这条曲线）。当前内容规模（400 条目）
  下它只占一帧的 1%，所以下一步是**增量压平**（按不可变块缓存实例、只重传变化区间），
  而不是先做微优化；只有在表格/长列表这类大内容上才值得立刻动。
- 动画期间 UI 线程仍在工作（这正是本次选择：状态层由控件层绘制）。

**已完成（增量压平：按不可变块复用压平结果）**

- `SceneFlattenCache`（`src/render/api/scene_builder.hpp`）：场景条目由不可变块拼成，块指针
  就是内容身份。缓存按块保存压平结果（实例、批次、局部图像槽、图层包围盒、逐条目实例起点），
  下一帧遇到同一个块只把实例整块搬过去，跳过逐条目的形状解析、剔除、SDF 烘焙与渐变重采样。
- 缓存块必须与周围场景无关，因此拼接时校验三件事：DPI 与视口、条目归属的图层游程、图层父链。
  任一不符就丢掉该块的缓存就地重压；整帧图像槽超过 `kMaxImageSlots` 时整体退回一次全量压平，
  结果与不缓存时逐字节相同。
- 可变尾部（这一帧新录的内容）永远就地压平，并与前一块的批次合并；缓存只在条目数达到
  `kFlattenCacheMinItems`（1024）时启用，小场景逐帧全量压平本来只要几十微秒。
- 实测（release，`[perf][scene]` 的 "Reusing flattened blocks beats re-flattening them"，
  8000 条目分成 8 块）：全量压平 **3.0–3.6 ms**，块全部命中 **0.66–0.71 ms（4.3–5.5 倍）**。
  剩下的成本是实例缓冲的一次整块拷贝（8000 × 736 B ≈ 5.9 MB），要再往下压得让上传按块进行。
- 端到端校验在 `tests/unit/render/scene_builder_tests.cpp` 的 `[flattencache]`：缓存输出与
  `buildScene()` 的实例、批次、图层跨度逐字节比较（首帧、稳态帧、只改一块、只改尾部、
  改视口、跨块图层）。

**验收**

- 动画期间命中/视觉一致。
- 没有视觉变化的输入不产生新的帧。
- 帧节拍不依赖任何写死的刷新率。

**菜单项原子化重构（2026-12）**：把 `Menu` 从“数据行 + 单个大绘制器”改成“`MenuItem` 原子控件 + `Menu` 组合容器”。

- 新增 `include/jewel/ui/controls/menu_types.hpp`（`MenuMark`、`MenuItemKind`）与
  `include/jewel/ui/controls/menu_item.hpp` / `src/ui/controls/menu_item.cpp`：`MenuItem : Control`
  携带 `label` / `shortcut` / `mark` / `icon` / `kind` / `submenu` / `command`，有独立的
  `MenuItemView` / `MenuItemVisual` / `createMenuItemVisual` 外观契约（MD3 实现在
  `src/style/md3/visuals/menu_item_visual.cpp`）；分组标题与分隔线是 `kind()` 不同的同一原子控件，
  不可聚焦、不可命中、不可激活。旧的 `menu_entry.hpp` 数据行删除。
- `Menu`（`menu.hpp/.cpp`）改为持有 `std::vector<Ref<MenuItem>>`，内部用可裁剪的 `MenuViewport`
  组合并滚动子控件；`MenuVisual` 收缩为容器契约（`shadowBleed()`、`contentPadding()`、
  `measure()`、`submenuAnchor(view, row)`、卡片/阴影 `paint()`），MD3 实现在 `menu_visual.cpp`。
  `Menu` 按整列内容向各 `MenuItem` 下发 `iconsPresent` / `marksPresent` / `submenusPresent`，
  让行首/行尾槽保持一致；测量、滚动与子菜单锚点按控件几何计算，不再需要 `MenuVisual::entryAt()`
  等行布局查询。
- roving focus：菜单只有一个 Tab 停靠点（当前行），`Menu` 拿到内容根焦点时按 `initialHighlight()`
  或第一行可选行确定当前项，把真实键盘焦点交给对应 `MenuItem`；方向键/`Home`/`End`/打字跳转
  移动当前行时焦点逐行转移，其余项 `focusable(false)`。菜单项上的按键冒泡给 `Menu` 统一处理，
  文本输入由获得焦点的 `MenuItem` 转发给 `Menu`；指针命中由真实 `MenuItem` 子控件完成。
- `ComboBox`、`TextBox` 默认右键菜单、`SplitButton` 浮层与画廊菜单全部改为构造 `MenuItem` 控件；
  画廊 `viewMenuEntries()` / `viewSubmenuEntries()` 返回 `std::vector<Ref<MenuItem>>`。
- 测试：更新 `[controls]` 菜单用例（含新增 “A menu gives its current row real roving focus”）、
  `[combobox]`、`[textbox]`、`[splitbutton]` 与 `MenuItem` 公共控件挂载表；文档同步更新 05-ui
  §12.2.5、08-design-language 与画廊注释。

**菜单外观对照 M3 Expressive 竖向菜单校准（2026-12）**：按官方 Menus specs 的 Vertical menus
重做 MD3 菜单容器与行视觉，修正此前按旧 baseline 数值绘制的外观偏差。

- 容器 `menu_visual.cpp`：改用 `SurfaceContainerLow`；活跃圆角 `corner-large`（16 DIP），打开子菜单后
  父菜单回落 `corner-medium`（12 DIP，新增 `MenuView::active`）；内容内边距 2 DIP；阴影改取 elevation 2
  的接触层（模糊 2 / 下移 1 / 12%）与环境层（模糊 8 / 下移 2 / 14%），留白 10 DIP；宽 112..280 与
  子菜单锚点不变。
- 行视觉 `menu_item_visual.cpp`：行槽 48 DIP 内缩 2 DIP 画 44 DIP 行形状（形状间 4 DIP、距卡片边
  4 DIP）、形状内左右 12 DIP；行文字与快捷键改用 `LabelLarge`；行首/行尾图标与标记槽 20 DIP、元素间
  12 DIP；选中行改用 12 DIP `TertiaryContainer` 药丸与 `OnTertiaryContainer` 前景，悬停/当前行 8%
  状态层、焦点行 10% 状态层与 3 DIP `Secondary` 焦点环（状态层普通圆角 8 DIP）；禁用内容 38%；
  分组标题改 `LabelLarge` / `OnSurfaceVariant`；分隔槽改 8 DIP，线宽 1 DIP 且左右各缩进 12 DIP。
- 测试同步更新菜单测量/滚动/绘制形状计数断言，并保持 roving focus、子菜单与各消费者行为不变；
  文档同步更新 05-ui §12.2.4/§12.2.5 与 08-design-language 的菜单令牌。

**菜单 Gap 分组补齐（2026-12）**：加入官方 M3 竖向菜单的 gap 布局变体。

- `MenuItemKind` 新增 `Gap`：不可见、不可命中、不可聚焦的分组边界标记；它占 6 DIP 布局槽
  （前组底部 2 + 组间 2 + 后组顶部 2），使相邻组容器之间正好留 MD3 的 2 DIP。
- `Menu::updateGroupBounds()` 按当前滚动偏移计算每个非空分组卡片的本地矩形并写进
  `MenuView::groups`；单一分组仍保留固定大卡片（滚动只移动行），多组时每组一张独立卡片。
- `Md3MenuVisual` 按 `groups` 为每组画 `SurfaceContainerLow` 圆角容器与 elevation 2 阴影
  （先画全部阴影再铺表面）；`Md3MenuItemVisual` 为 `Gap` 返回 6 DIP 的不可见槽。
- `Separator` 仍是同一卡片内的 divider 变体；新增 `[controls]` 用例覆盖 Gap 高度、两张卡片
  位置（2 DIP 间隙）、文本与阴影数量以及键盘跳过 Gap。
- 文档同步 05-ui §12.2.5、08-design-language 与控件头文件注释。

**菜单焦点环、悬停与组边缘圆角校准（2026-12）**：

- 焦点环与悬停分离：`MenuItemView` 增加 `focusVisible`；菜单打开时只交真实 roving focus、不画
  焦点环，键盘导航/激活/打字跳转才把当前行标记为焦点可见；鼠标悬停走 `highlightFromPointer`，
  只换高亮/悬停状态层，不移动真实焦点（`focusable` 不变）并清除焦点环。
- 焦点环改为沿 `MenuItem` 自身圆角形状外扩 1 DIP 留白后描 3 DIP `Secondary`，圆角随行形状
  同心放大（外缘贴卡片边），不再画固定在行槽上的 8 DIP 圆角矩形。
- `MenuItemView` 增加 `firstInGroup` / `lastInGroup`：`Menu` 在每个分组内标出首尾选项，MD3
  行视觉把它们贴近容器外缘的圆角同心放大到 12 DIP（容器 16 − 内缩 4），其余内角保持 8 DIP。
- 补齐 `[controls]` 用例覆盖“悬停不显示焦点环且不夺焦、键盘后出现焦点环”；文档记录官方面板
  trailing icon / badge / supporting text 尚未落入 `MenuItem` 的缺口。

**MenuItem Anatomy 补齐（2026-12）**：

- `MenuItem` 新增 `supportingText()`（标签下第二行 `BodySmall`）、`badge()`（16 DIP 大徽标：
  `LabelSmall`、左右 4 DIP 内边距、最小宽 16 DIP、`PrimaryContainer` / `OnPrimaryContainer`、
  Full 圆角）与 `trailingIcon()`（20 DIP SVG，与行首图标共用绘制逻辑），并增加对应属性键
  `SupportingTextProperty` / `BadgeProperty` / `TrailingIconProperty` 与声明式快照字段；`shortcut()` 明确对应
  M3 的 trailing text 槽。
- `MenuItemVisual` 按官方 Anatomy 排布：44 DIP 行形状内容纳 20 行高的标签与 16 行高的辅助
  文本（上下各 4 DIP，48 DIP 行槽不变）；尾部元素按“标签 → 徽标 → 快捷键 → 行尾图标 →
  子菜单箭头”右对齐，元素间距 12 DIP；行尾图标槽由 `trailingIconsPresent` 共享预留。
- 修正首尾边缘判定：`MenuItemView` 的 `firstInMenu` / `lastInMenu` 按整列行序计算，Heading、
  Separator 与 Gap 等行同样占行位置；只有整列首尾行放大外角，Gap 两侧保持 8 DIP 小圆角。
- MD3 菜单容器的 Gap 分组：首组只保留上外角大圆角（16 DIP），末组只保留下外角大圆角，
  朝向 Gap 的组边缘用 `corner-medium`（12 DIP），Gap 侧行形状同步用 `corner-small`（8 DIP），
  两者保持 4 DIP 同心差；外侧 16 DIP 与首尾行 12 DIP 也保持同心。
- 新增 `[controls]` 用例覆盖辅助文本、徽标与行尾图标的测量和绘制；文档同步 05-ui §12.2.5、
  08-design-language 与控件头文件注释。

**TextBox 右键菜单改用 Gap 分组（2026-12）**：默认文字处理菜单的三组命令改用两道
`MenuItemKind::Gap` 分隔，呈现为三张带 2 DIP 间隙的独立圆角卡片（原先是同一卡片里的
`Separator` 分隔线）；`[textbox]` 用例同步断言 Gap 类型与 8 行结构，文档 05-ui §9.4.1 同步。

**菜单 Gap 圆角可读性修正（2026-12）**：1x DPI 下 8 DIP 的组间隙圆角只有约 2.3 px 弧高，
视觉上退化成斜直切角，4 DIP 的行状态层圆角更几乎是直角；同时 2 DIP 的 Gap 缝在浅色主题下被
相邻两组阴影压成深色细线，进一步削弱了圆角的可读性。调整 `MenuVisual` 的 Gap 内角为
`corner-medium`（12 DIP），`MenuItemVisual` 的普通/悬停/焦点状态层圆角为 `corner-small`
（8 DIP），首尾行外角仍为 12 DIP、容器外角仍为 16 DIP，保持 4 DIP 同心差；选中行仍用 12 DIP
药丸。视觉核对 `control_gallery --textbox` 的默认右键菜单，Gap 两侧圆弧和悬停行圆角在 1x 下
均清晰可辨，外层大圆角与小圆角的层级不变。

**分层窗口边缘与阴影合成修正（2026-12）**：窗口内/离屏直出时圆角平滑，实机分层浮层上却出现
发白的锯齿边。排查读回的 BGRA 像素发现：离屏目标 `R8G8B8A8_SRGB` 在线性空间混合后写回的是
`sRGB(linear(C) × alpha)`；分层窗口按 sRGB 字节空间解释预乘色，直接合成会对背景做
`P_stored + bg × (1 - a)`，白色半透明边缘因此被抬亮（alpha 128 的白色边缘存 188 而非 128）。
只按 alpha 做 sRGB 字节空间预乘虽然能修正亮底上的白边，却会让黑色阴影按原 alpha 与亮背景混合，
比窗口内线性结果更黑更硬。`RenderService::renderLayer()` 现在逐像素经 `layeredWindowPixel()`：
颜色取 `sRGB(linear(C))`，再按峰值通道要求 DWM 在纯黑与纯白背景上的合成结果分别等于线性合成
端点，反推出等效 alpha 并夹取到合法预乘范围，最后交换 R/B；`[window]`
"Layered window pixels match linear compositing in DWM sRGB space" 覆盖白边、黑色阴影与各覆盖率
中性色的量化误差。实机 `control_gallery --textbox` 右键菜单外缘与阴影不再与窗口内偏离。

**圆角边框外发白光晕（2026-12）**：Everyday 菜单、卡片、对话框等表面把纯色填充与 1 DIP 边框
作为两条独立条目先后绘制。圆角抗锯齿像素上填充与边框有相同覆盖率，先填充后边框会把 alpha 叠成
`a + a(1-a)`，颜色也更偏向白色填充，在灰色边框外形成一层发白的高 alpha 像素（直边因对齐像素
格点不显现，暗色因为填充与阴影都深而不明显）。现在 UI `SceneComposer` 在边框紧跟同形状纯色填充
时把两条合并为一条 `ShapePaint::Border` 条目（`brush` 携带填充色）；片元着色器在边框分支用外轮廓
覆盖率、边框带面积和填充/边框透明度一次算出合成颜色与 alpha（含虚线），外轮廓覆盖率只乘一次。
新增 golden "A filled border applies its outer antialias coverage once" 与 `[paint]` 合并用例。

**脱离控件树条目的主题刷新（2026-12）**：`NavigationView` 折叠带子项的条目时，子项会被
`NavigationItemHost` 用 `setChildrenQuiet` 暂时移出控件树（`parent()` 为空），切换主题只遍历
当前树，脱树的二级项收不到失效；展开重挂后场景片段仍按未变的 `contentStamp` 复用旧主题的
字形颜色，要等悬停改状态才重绘。`Widget::setChildrenQuiet` 现在识别新挂回的子控件：自身没有
独立 `theme_` 覆盖时递增 `propertyVersion_`/`subtreeStamp_`/`contentStamp_` 并向下
`invalidateThemeTree()`，重新挂载即重新继承当前祖先主题并丢弃旧显示列表与场景缓存。新增
`[navigationview]` 用例 "A navigation child row refreshes its theme after being reattached"
核对折叠→换主题→展开后全部字形使用新主题色。

**SVG 小尺寸路径描边清晰度（2026-12）**：路径距离场原来按每个设备像素 1 纹素烘焙，16/24 DIP
图标里 1～2 像素宽的描边经片元双线性距离插值后边缘被抹成约两像素过渡，小尺寸显得发糊。
`render::scene_builder` 将路径 SDF 烘焙提高到每个设备像素 2×2 纹素，轮廓采样距离更接近
真实值、抗锯齿过渡收窄到约一像素；`[scenebuilder]` 同步核对 `sdfInfo[1]` 与贴图像素尺寸。

**SVG 放大描边折返尖刺（2026-12）**：放大渲染标准图标时 `GitBranch`/`GitMerge` 的线头会
冒出 24×24 视口。根因是 `Path::stroked` 的 `appendSide()` 对内侧总取斜接交点：椭圆弧末端
切线与下一段直线方向相反（点积约 -0.9997），`cos(θ/2) ≈ 0.008` 把斜接长度放大到半宽的
数十倍（描边后墨迹 y 到 -65/88）。现在折返处（点积 ≤ -0.9995）圆角连接按 incoming 方向
补 16 段半圆端帽，斜接/斜切连接退化为两侧法向端点，线头不再越界。`[dash]` 新增
"A rounded join at a 180-degree reversal forms a cap"，`[icons]` 对全部标准图标核对描边后
墨迹包围盒仍落在 24 单位 viewBox 内。

**菜单容器圆角平滑过渡（2026-12）**：打开子菜单时父菜单从 `corner-large`（16 DIP）回落到
`corner-medium`（12 DIP），原本在 `MenuVisual::paint()` 里按 `MenuView::active` 直接二选一导致
跳变。`MenuVisual` 新增 `stateChanged(MenuView)` 钩子，`Md3MenuVisual` 用 `activeProgress_`
锚定变量（1=活跃、0=回落）在两条 `MenuView` 状态变化时启动 `anim::tween`：展开子菜单用
`StandardAccelerate`、关闭恢复用 `StandardDecelerate`，`paint()` 用进度在 12..16 DIP 间插值
外角（Gap 内角仍固定 12 DIP）；`Menu` 在 `items()` 重置、`expand()`、`collapseSubmenu()` 与
重新聚焦重置展开行时调用 `visual_->stateChanged()`。新增 `[controls]` 用例
"A menu container animates its outer corners when a submenu opens"，核对展开/恢复的起点、
中间值与终点并非跳变；文档 05-ui §12.2.5 与 08-design-language 同步。

**Snackbar 控件与窗口浮层接入（2026-12）**：按官方 MD3 Snackbar specs 落地底部非模态消息条。

- 新增 `include/jewel/ui/controls/snackbar_result.hpp`（`SnackbarResult { None, Dismissed, Action }`）与
  `snackbar.hpp/.cpp`：`Snackbar : Control` 携带 `text()` / `action()` / `closeIcon()` / `duration()`
  （默认 4000 ms，0 为常驻，负值归 0）/ `dismissOnEscape()`、结束回调 `onClosed()` 与声明式命令；
  属性键 `TextProperty` / `ActionProperty` / `CloseIconProperty`（重新测量）与 `DurationProperty`（只写状态）。
- 外观契约追加 `SnackbarView` / `SnackbarVisual` / `createSnackbarVisual()`，MD3 实现
  `src/style/md3/visuals/snackbar_visual.cpp`：`InverseSurface` 容器、`corner-extra-small` 4 DIP、
  elevation 3 风格柔和阴影；消息 `BodyMedium` `InverseOnSurface`（最多两行省略）、动作 `LabelLarge`
  `InversePrimary`（高 40、左右 12、仅右侧 8）、关闭按钮 40×40（24 DIP `StandardIcon::Close`，新增
  标准图标 Close，`kStandardIconCount` 6→7）；单行 48 / 双行 68 DIP、底距 16、宽
  344..672（<600 DIP 宿主铺满可用宽），底部居中、动作与关闭右端垂直居中；按钮状态层 8/10/10%、
  涟漪与 3.5 DIP 外扩焦点环复用 `InteractionFeedback`。
- 交互：只有容器本体参与命中（`surfaceGeometry()`），容器外点击穿透到内容；动作与关闭按钮按下
  抬起同目标才算点击，分别以 `Action` / `Dismissed` 结束；`←`/`→` 在可用目标间切换并回绕、
  `Enter`/空格激活、`Esc` 关闭（可关）；`Tab` 不拦截。
- 窗口：`Window::showSnackbar()` / `dismissSnackbar()` / `isSnackbarOpen()` / `currentSnackbar()`，
  消息条挂在内容之上、对话框之下；`duration()` 由窗口计时并在到点时收起；替换旧条先以
  `Dismissed` 结束旧条；无原生窗口或不可见时立即完成（有动画时按 `StandardAccelerate` 淡出下滑
  8 DIP 后摘除再回调，检查自保防回调重入）；`mountContent()` 重新协调时按 content → snackbar →
  dialog 顺序保留三层；`Snackbar` 自身用 `reveal_` 锚定变量在 `StandardDecelerate` 下淡入上滑
  8 DIP，`reveal<1` 建立整层透明图层。
- 测试：新增 `tests/unit/ui/snackbar_tests.cpp`（`[snackbar]` 7 例 / 107 断言）覆盖动作/关闭与
  单次回调、非目标/错位抬起/取消、键盘与 `Esc`、底部居中/48/68/344..672/窄宿主几何、属性键与
  元素载荷/命令、窗口挂载/替换/非容器穿透、`reveal` 淡入；`controls_tests.cpp` 公共控件挂载表与
  `header_hygiene/include_all.cpp` 纳入新头；`control_gallery --snackbar` 增加实机演示。
- 文档：05-ui §7.1.16 与 §12.2.2、08-design-language 组件映射同步。

**SnackbarService：消息条队列与存留策略（2026-12）**：把“连续多条消息 / 定时关闭 / 手动关闭”
从单窗口逃生口提升为 UI 线程级服务。

- 新增 `include/jewel/ui/snackbar_service.hpp` / `src/ui/snackbar_service.cpp`：
  `SnackbarTimeout { Auto, Short, Long, Indefinite }`（`Short` 4 s、`Long` 10 s）、
  `SnackbarPolicy { Queue, Replace, Coalesce }`、`SnackbarPriority { Low, Normal, High }`、
  `SnackbarTicket` 与 `SnackbarRequest`（文字、动作、`onAction`、关闭按钮、存留策略、精确时长覆盖、
  策略、优先级、`key`、`onClosed`）。`Application::snackbarService()` 提供应用级实例，按窗口维护
  队列。
- 存留解析：显式 `duration` 优先（≤0 不自动收起）；`Auto` 带动作时不自动收起（MD3 要求可操作的
  消息条不自动关闭），多行或超过 60 个码点的长文本 10 s，其余 4 s；解析为不自动收起且无动作时
  自动补关闭按钮。计时在出现过渡完成后开始；指针悬停或键盘焦点在消息条上时暂停、离开后按剩余
  时间继续。到时以 `TimedOut` 结束。
- 队列：同一窗口一次一条，退出过渡结束后显示下一条；`Queue` 按优先级与到达顺序排队，默认上限 16
  （`maxQueued()` 可调），溢出丢弃最低优先级、最晚到达项并以 `Cancelled` 回调；`Replace` 清空
  排队项并收起当前项后立即显示新消息；`Coalesce(key)` 合并排队同键项或原地刷新正在显示的同键项
  并重置计时；`dismiss(ticket)` / `dismissCurrent()` / `dismissAll()` 提供手动关闭。
- `SnackbarResult` 扩展 `TimedOut` / `Replaced` / `Cancelled`：窗口自身超时以 `TimedOut` 结束、
  直接替换旧条以 `Replaced` 结束、窗口关闭时当前与排队请求以 `Cancelled` 结束；`Window` 在产帧与
  输入事件时推进服务，输入事件负责暂停/恢复，服务通过窗口内部延时叫醒安排到点收帧；窗口关闭时
  先通知服务清理队列再静默摘除控件。
- 测试：新增 `tests/unit/ui/snackbar_service_tests.cpp`（`[snackbarservice]` 8 例 / 152 断言）覆盖
  Auto/显式时长/负时长、定时关闭与动作手动关闭、队列顺序与结果、Replace、Coalesce（排队与原地刷新）、
  优先级与队列上限、悬停/焦点暂停恢复、`dismissAll`、窗口关闭 `Cancelled`；更新 `[snackbar]` 替换
  结果断言。文档 05-ui §7.1.16/§7.1.17、08-design-language 同步。

**TooltipService：提示条服务与附加属性（2026-12）**：把悬停提示条从窗口里的私有计时器提升为
UI 线程级服务，配置以附加属性写在控件上。

- 提示服务与容器布局共用 `AttachedProperty<T>`，文本、枚举和时间按原生类型存储。
- 新增 `include/jewel/ui/tooltip_service.hpp` / `src/ui/tooltip_service.cpp`：
  `TooltipTrigger { Hover, Focus, HoverOrFocus }`、`TooltipOptions`（`text`、`placement`、
  `trigger`、`showDelay` 默认 600 ms、`duration` 默认 0 = 一直显示、`gap` 默认 6 DIP）；
  七把附加属性键 `TextProperty` / `PlacementProperty` / `TriggerProperty` / `ShowDelayProperty` /
  `DurationProperty` / `GapProperty` / `ConstrainToOwnerProperty`；`attach(Element/Widget, options)`、
  `optionsOf()`、`show()` / `hide()` / `hideAll()` / `dismiss()`、`isShowing()` /
  `currentOptions()`、`tick()`；`Application::tooltipService()` 提供应用级实例。
- 触发与计时：从悬停/焦点控件沿父链找最近一个带非空提示文字的祖先，按 `trigger` 过滤；
  `showDelay` 到点显示，同一时刻只显示一条（跨窗口亦然，悬停优先于焦点）；`duration > 0` 时
  到点自动收起。`dismiss()` 抑制当前锚点直到悬停/焦点离开；指针按下、滚轮、按键、菜单/对话框
  弹出、窗口失去激活与隐藏/关闭都会立即收起。窗口把悬停、焦点、指针移动与输入事件转交服务，
  `FocusManager` 新增 `onFocusChanged()` 回调；服务经宿主服务表（`HostServices::tooltips`）接线，
  窗口把提示条截止时间与动画节拍、消息条叫醒合并为同一个平台定时器。
- 测试：新增 `tests/unit/ui/tooltip_service_tests.cpp`（`[tooltipservice]`）覆盖附加属性往返
  （字符串/枚举/毫秒/间距）、兼容 `Widget::tooltip()` 回退、悬停延迟与移开收起、焦点/悬停触发
  条件、驻留时间自动收起、`dismiss` 抑制与离开恢复、跨窗口唯一性、手动显示与窗口隐藏/关闭清理、
  祖先提示解析；`control_gallery --tooltips` 增加实机演示。文档 05-ui §7.1.18/§12.2.4、
  §13.1、08-design-language 同步。

**FAB 控件（2026-12）**：按官方 MD3 FAB / Extended FAB specs 落地悬浮操作按钮。

- 新增 `include/jewel/ui/controls/fab.hpp` / `src/ui/controls/fab.cpp`：`Fab : Button` 继承点击、
  空格/回车、焦点、禁用与命令；图标是子元素（`ContentControl` 内容，按图标槽等比缩放并把
  `currentColor` 写成内容色），标签复用 `Button::TextProperty`（`label()`）。尺寸枚举
  `style::FabSize { Small, Regular, Large, Extended }` 与 `Fab::SizeProperty`（`"Fab.Size"`，重测）；
  `variant()` 支持 `"primary"`（默认）、`"secondary"`、`"tertiary"`、`"surface"`。标签非空或
  `size(Extended)` 时按扩展形态排版。
- 外观契约追加 `FabView` / `FabVisual` / `createFabVisual()`，MD3 实现
  `src/style/md3/visuals/fab_visual.cpp`：Small 40×40 / 圆角 12 / 图标 24；Regular 56×56 /
  圆角 16 / 图标 24；Large 96×96 / 圆角 28 / 图标 36；Extended 高 56、最小宽 80、圆角 16、
  leading 16 / trailing 20 / 间距 12、`LabelLarge` 标签。elevation 3 阴影（悬停 level4、按下
  回落 level3）、状态层/水波纹/3.5 DIP 焦点环复用 `InteractionFeedback`；四种配色分别取
  PrimaryContainer / SecondaryContainer / TertiaryContainer / SurfaceContainerHigh 及对应内容色，
  禁用态容器 12%、内容 38%、无阴影；`iconBounds()` 给出图标槽并由控件排布。
- 测试：新增 `tests/unit/ui/fab_tests.cpp`（`[fab]` 4 例）覆盖四种尺寸与扩展标签测量、图标槽
  位置与缩放、点击/键盘/禁用/命令、声明式属性与工厂类型、四种配色与禁用绘制、悬停层/水波纹/
  悬停高度/焦点环；`controls_tests.cpp` 公共控件挂载表与 `header_hygiene/include_all.cpp` 纳入
  新头；`control_gallery --fab` 增加实机演示。
- 文档：05-ui §7.1.19、08-design-language FAB 映射同步。

**Badge 控件（2026-12）**：按官方 MD3 Badge specs 落地状态标记控件，附着配置走附加属性。

- 新增 `include/jewel/ui/controls/badge.hpp` / `src/ui/controls/badge.cpp`：
  `Badge : Control` 作为独立徽标（`Badge()` / `Badge(std::string)`、`text()` 与
  `Badge::TextProperty`）及附着徽标的外观承载；`BadgeOptions { text, anchor, offset }` 写入附加
  属性：`Badge::AttachedTextProperty`（字符串；设置过即显示，空串=小徽标圆点）、
  `Badge::AnchorProperty`（`BadgeAnchor` 九种方位，默认 `TopRight`，徽标中心对准锚点控件
  对应点）、`Badge::OffsetXProperty` / `Badge::OffsetYProperty`（在锚点上平移徽标中心）。
  声明式元素推荐直接逐项附加；`Badge::attach()` 作为批量写入便捷入口，`Badge::optionsOf()`
  读取，`Badge::detach()` 移除。附着在任意 `Widget` 上，不改锚点控件类型与布局。
- 框架：`Badge::AttachedTextProperty` 通过通用 `DecorationProperty` 在前景层用
  `BadgeVisual` 把附着徽标画在子内容之后（使用只回退主题令牌的宿主，锚点外观覆盖不染到徽标），
  锚点命中与焦点不变；协调器记录元素上次声明的附加属性并在重建时清除已删掉的项。
- 外观契约追加 `BadgeView` / `BadgeVisual` / `createBadgeVisual()`，MD3 实现
  `src/style/md3/visuals/badge_visual.cpp`：小徽标 6×6 / Full 圆角 3；大徽标高 16、最小宽 16、
  最大宽 34、左右各 4 DIP、`LabelSmall` 单行字符省略、Full 圆角 8；容器 `Error`、标签
  `OnError`；独立徽标上的 `background()` / `foreground()` / `cornerRadius()` 覆盖经
  `VisualHost` 生效。
- 测试：新增 `tests/unit/ui/badge_tests.cpp`（`[badge]` 5 例）覆盖小徽标 6×6、大徽标 16×16 /
  最大宽 34、动态与声明式 `TextProperty`、不可聚焦、Error/OnError 与形状绘制、外观覆盖、独立徽标
  点击穿透、九种 `BadgeAnchor` 的中心定位，以及附加属性附着（`Badge::attach`、`anchorProperty`、
  `offsetX/Y`、`optionsOf`、`detach`、重建清除、前景层次序、偏移与点击穿透）；
  `controls_tests.cpp` 公共控件挂载表与 `header_hygiene/include_all.cpp` 纳入新头；
  `control_gallery` 的 Badge 页演示独立徽标、默认右上角与多种附着方位。
- 文档：05-ui §7.1.20、08-design-language Badge 映射同步。

**TitleBar 控件与窗口状态操作（2026-12）**：为 `WindowMode::TitleBarless` 落地自绘标题栏与
窗口级最小化/最大化/还原/系统菜单能力。

- 新增 `include/jewel/ui/controls/title_bar.hpp` / `src/ui/controls/title_bar.cpp`：
  `TitleBar : Control`（不可聚焦，不进 Tab 链），`title()` / `TitleProperty`（为空跟随所在窗口
  `Window::title()`，非空以自身为准）、`showMinimize()` / `showMaximize()` / `showClose()` 与
  对应属性键、`hoveredButton()` / `pressedButton()`。标题区左键按下调用 `Window::drag()`，
  500 ms 内同位置第二次按下调用 `Window::toggleMaximize()`；右键按指针屏幕位置调用
  `Window::showSystemMenu()`；系统按钮分别调用 `minimize()` / `toggleMaximize()` / `close()`。
  按钮悬停/按下/取消与禁用状态完整清理，隐藏按钮后命中区自动重排。
- 窗口与平台：公开 `WindowState { Normal, Minimized, Maximized }` 及 `Window::minimize()` /
  `maximize()` / `restore()` / `toggleMaximize()` / `state()` / `isMaximized()` /
  `isMinimized()` / `showSystemMenu(Point)`（尚未显示时记录状态，显示时应用；窗口标题变化与
  平台尺寸消息带来的状态变化递归使内容测量/绘制失效）；`IWindow` / `Win32Window` 补齐
  `minimize`/`maximize`/`restore`/`isMaximized`/`isMinimized`/`showSystemMenu`，Win32 使用
  `ShowWindow`、`IsZoomed`/`IsIconic` 与 `GetSystemMenu` + `TrackPopupMenu` +
  `WM_SYSCOMMAND`。同时修复最小化恢复黑屏：最小化时 `present()` 不再提交空视口场景（避免
  交换链被按 0 尺寸重建），`publishViewport()` 记录空视口并在恢复时重新录制内容、请求一帧。
- 外观契约追加 `TitleBarButton` / `TitleBarView` / `TitleBarVisual` /
  `createTitleBarVisual()`；`StandardIcon` 增加 `Minimize` / `Maximize` / `Restore`（共 10 枚）。
  MD3 实现 `src/style/md3/visuals/title_bar_visual.cpp`：高 48 DIP、`SurfaceContainer` 底、
  1 DIP `OutlineVariant` 分隔线、`TitleMedium` 单行省略标题、右侧 46×48 三按钮（16 DIP 图标），
  非关闭按钮悬停 8% 状态层 + 按下水波纹，关闭按钮悬停/按下 Error/OnError，禁用层 38%。
- 测试：新增 `tests/unit/ui/title_bar_tests.cpp`（`[titlebar]` 5 例）覆盖自然宽度与按钮档位、
  标题跟随与自身覆盖、悬停/按下/关闭 Error/禁用绘制、窗口状态转发、单击/双击标题区、
  隐藏关闭按钮重排与关闭窗口；`controls_tests.cpp` 公共控件表、`header_hygiene/include_all.cpp`
  与 `tests/unit/ui/CMakeLists.txt` 纳入；`control_gallery --titlebar` 增加实机演示。
- 文档：05-ui §7.1.21/§12.2.1/§12.3.1、08-design-language TitleBar 映射同步。

**补做：动画帧驱动与控件过渡值**

- **时钟落在窗口上**：`Window::Impl` 拥有一个 `anim::AnimationScheduler`，`produceFrame()`
  每帧用 `FrameClock` 的真实时间差推进它（单帧上限 32 ms，泵空闲后的大差值不会把新起的过渡
  从起点拽到终点）。控件通过 `Widget::animationScheduler()` 沿父链取到它——控件不需要自己
  持有时钟，也不需要知道窗口类型。
- **起动画的入口**：`Control::animate(Animation, options)`；句柄是播放状态的唯一所有者，
  因此控件把句柄留在自己身上、播完清理。控件没挂进窗口（没有时钟）时直接落到终点，界面不会
  停在过渡中间。
- **过渡值不占属性表**：`anim::AnimatedValue<T>`（`animated_value.hpp`）是一块"能读能写的
  地方"——通道身份就是存储地址，写得变了就回调宿主（`Control::animatedValue()` 已接成
  `invalidatePaint()`），存储销毁后仍在播的动画写入变成空操作。`bind()` 因此同时接受属性目标
  与锚定变量。
- **`Button` 按此重写**：`CommonStates`（普通 / 悬停 / 按下）与 `FocusStates` 两组并行状态，
  输入到达时主动 `goToState()`，进入动作把悬停/按下/焦点三个锚定变量动到目标值（淡入
  `StandardDecelerate`、淡出 `StandardAccelerate`，时长走 `Theme::motion()`）；绘制时读这三个
  值画出状态蒙版（同一轮廓的第二次半透明填充，不建图层）与焦点环透明度。`paintFocusRing()`
  改成接受不透明度参数，是否画由控件自己决定。
- 端到端实测（Release，`control_gallery`）：悬停后帧泵按 5–16 ms 持续产帧、动画活动数为 2，
  按钮填充在 sRGB 上从 `(103,80,164)` 平滑过渡到 `(125,109,173)`（线性空间里正好 8% 的
  `OnPrimary`），移出后回到原色；用例 `[animatedvalue]`（4 例）与 `[controlstate]` 的
  "两组状态并行" / "蒙版叠加在填充之上" 覆盖了链条两端。
- **`ToggleSwitch` 照同一模式落地，几何与配色逐条对齐 MD3 token**
  （`md-comp-switch` v0_192）：`CommonStates`/`FocusStates`/`CheckStates` 三组并行，四个锚定
  变量（悬停 / 按下 / 焦点 / 选中进度）决定一切——控件本体 60×48（轨道 52×32 居中 + 四周给
  40 DIP 状态层留位，命中区域因此是 MD3 的 48 触摸目标）；滑块 16（未选中）/ 24（选中）/
  28（按下，两种状态同径，以静止圆心为锚）；轨道只在选中进度上混色（`SurfaceContainerHighest`
  ↔ `Primary`）且交互时不染色；未选中的 2 DIP 描边随选中淡出；状态层是滑块下面的 40 DIP 圆
  （颜色按选中取 `OnSurface`/`Primary`，强度取 8%/12%/12% 的最大值）；滑块在交互中换成
  `OnSurfaceVariant`/`PrimaryContainer`，禁用态选中的滑块是实心 `Surface`。
- 实机实测（`control_gallery`）：悬停 → 滑块变 `OnSurfaceVariant`/`PrimaryContainer` 并出现
  40 DIP 状态层圆；点一下后轨道过渡到 `SurfaceContainerHighest`、滑块滑到左侧并缩到 16 DIP；
  未选中按住时直径 16 → 28、圆心不动。
- 逐个控件的交互细节按这两处的写法继续展开（`TextBox`、`CheckBox`、`ScrollViewer` …）。
- **`TextBox` 从单行扩到多行编辑器**（设计 05 §9.4.1）：`wrapping(Wrap)` 按内容宽度折行、
  `acceptsReturn(true)` 放行回车，两者任一打开都算多行——期望高度随内容增长，实际高度不够时
  纵向滚动（滚轮 ±`kNotchStep`、`PageUp/PageDown`、光标移动自动滚进可见区域、右缘滚动指示
  条）；导航改成按 `TextLayout::lines()` 的视觉行给出字节区间，`Home`/`End`/`↑`/`↓` 因此对软
  折行与显式换行一视同仁，另加 `Ctrl+←/→` 按词、`Ctrl+Home/End` 到文首尾；光标闪烁用
  `forever(Keyframes<float, Step<float>>)` 动 `caretOpacity_`（`motionScale() <= 0` 时不启动）。
  整形结果按 `(宽度, DPI, 文本版本, 占位标志)` 缓存，文本/折行/DPI 变化才重排。
- 顺手补了一个框架缺口：输入文字会让期望高度变化，但窗口原来只在 resize 与组件重建时重跑
  `LayoutEngine`，多行盒子因此一直停在单行高度。现在 `present()` 还检查
  `WidgetAccess::layoutRequested()`（根节点上的待测量标记）；只改绘制不会触发重排，
  用例"输入会让窗口补一次布局"（`[textbox]`）覆盖这条链。
- `[textbox]` 七个用例走真实路由事件与真实排版：回车放行条件、折行后的行数与期望高度、
  视觉行上的移动与 `Home`/`End`、短盒子滚到底与滚轮、`Ctrl` 按词移动、点击拖拽选择、
  输入触发重排。
- **打字"看不见"的两个真因**：其一，控件的绘制指令列表按 `paintVersion` 缓存，而编辑只置了
  测量脏标记，于是旧列表被一直重放——新字符要等到光标闪烁这类别的失效才出现（表现为"光标动
  了、字要过一会儿才有"）；编辑路径现在同时 `invalidatePaint()`。其二，Windows 对 `Ctrl+A`、
  退格、回车也会发一个 `WM_CHAR`（0x01/0x08/0x0D），这些控制字符原来被当成文本插入，退格于
  是去删看不见的字节（"删了却看不出删了什么"）；现在整段过滤。
- **输入法组合**：`WM_IME_COMPOSITION`/`GCS_COMPSTR` 变成就地显示的组合串（下划线，参与排版），
  `GCS_RESULTSTR` 提交，`WM_IME_CHAR` 不再经 `DefWindowProc` 二次转换（原来同一段文本会被插
  两次），组合期间的按键不再投递给控件（退格/回车属于输入法）。用例覆盖组合串只显示不写入、
  组合期间退格不动正文、组合串画一条下划线、控制字符被忽略、汉字退格整字删除。
- **打字延时**：两处修正。其一，光标闪烁每次移动都新起一个无限动画却从不停止——句柄是
  播放状态的唯一所有者，旧的留着就每帧多推进一个，打字越久越卡，失焦后窗口还会一直按
  16 ms 泵帧；现在 `restartCaretBlink()` 先停旧的再起新的，失焦直接停掉（用例"每次移动
  光标都替换闪烁而不是叠加"用一个替身窗口的调度器数活动动画）。其二，字体覆盖判定原来
  每个码位都重新枚举字族的字体面（约 5 µs/码位），打字等于把整段重新问一遍；
  `TextEngine::covers()` 改为按（字族, 码位）记答案，2000 字符的分段从 10.7 ms 降到
  0.34 ms，单次按键（输入 + 布局 + 场景）从 13.1 ms 降到 2.2 ms。
- **冷字形晚一帧**：已经光栅化过的字立刻出现、没见过的字要等光标闪一下，问题落在图集页
  快照上。`SceneComposer` 原来把复用片段随身带的页快照直接塞进场景——那是该片段产出时的
  版本；本帧后段又有别的子树往同一页写进新字形时，旧快照会排在后面交给后端，用旧像素盖掉
  刚写好的字形，于是这一帧采样到空白。现在片段只贡献页 id，`appendAtlasPages()` 在一帧
  最后统一按当前版本取快照（像素按版本共享，版本没变时只是复制指针，没有额外拷贝）；
  后端也把 `uploadedVersion == page.version` 放宽成 `>=`，页版本只前进，旧快照一律忽略。
  golden 用例"新字形在加上它的那一帧就画出来"（`tests/golden/ui/text_repaint.cpp`）照这个
  次序搭场景：两个文本框，前一个片段被整段复用、后一个打字，断言本帧快照版本已前进、且
  画面深色像素变多。
- **剪贴板与输入法候选窗**：`Ctrl+C/X/V`（外加 `Ctrl+Insert`/`Shift+Delete`/`Shift+Insert`
  的老习惯）走新增的平台剪贴板（`src/platform/api/clipboard.hpp`，`CF_UNICODETEXT`，
  打开失败按 8 ms 重试 5 次）；UI 层在 `src/ui/clipboard.hpp` 留了替换接缝，单元用例用假
  剪贴板，只有 `platform.clipboard` 那组才碰真实剪贴板（先存后还）。剪切先复制再删——写不
  进去就保留文本。粘贴与键入共用一条过滤：单行不吃换行、`CR` 丢掉、制表符只在粘贴时换成
  空格（键入的 Tab 属于焦点导航）。输入法这一轮补的是"输入窗跟随光标"：`WM_IME_SETCONTEXT`
  清 `ISC_SHOWUICOMPOSITIONWINDOW`（组合串由控件自己画，不让输入法再悬浮一个窗）；
  `Widget::reportImeCaret()` 沿父链把光标矩形换算到窗口坐标，`Window` →
  `IWindow::setImeCaretRect()`，Win32 侧用同一个矩形喂三条通道——组合字体
  （`ImmSetCompositionFont`，高度取光标行高）、组合窗（`CFS_FORCE_POSITION`，客户区坐标）、
  候选窗（`CFS_CANDIDATEPOS`，屏幕坐标），加上 `WM_IME_REQUEST`/`IMR_QUERYCHARPOSITION`
  用屏幕坐标回答"光标在哪"。三条缺一不可：搜狗（原生 IMM32）看组合窗与组合字体，微软拼音
  （TSF 经 IMM32 兼容层）不认候选窗表单、只信字符位置请求，只给一条就会出现"一个准一个
  跑偏、还高一点点"。框架不解释输入方式：组合、候选、翻页归输入法，框架只把提交的文字
  送进控件、把组合串拿来就地显示。
- **撤销/重做**：`Ctrl+Z` / `Ctrl+Y`（`Ctrl+Shift+Z` 同重做）。文本框还没有文档模型，
  历史因此按快照走：每一步只存编辑前的文本与光标、选择（上限 100 步），连续键入合并成
  一步，光标移动、选区变化、换焦点、输入法组合都打断合并；退格/删除/剪切/粘贴各占一步。
  剪切先写剪贴板再删文本，撤销才能把剪掉的那段放回去；程序化 `text(...)` 等于换新文档，
  两个栈一起清空。用例覆盖"键入合并成一步""光标移动另起一步""剪切/粘贴各占一步且重做
  历史会被新编辑清掉""程序化设置清历史"。
- **重建会清掉输入**：控制台示例里点「确定」按钮，多行输入框的文字没了。原因不在文本框，
  而在协调器：`Widget::operator Element()` 的快照包含控件的**全部**属性（`Text` 也在内），
  而协调器每次重新协调都把整张属性表原样推回控件。示例里第一个盒子绑了 `state.typed`，
  双向写回让它自己活下来；第二个盒子没有绑定，于是被声明快照里的空串覆盖，正好等价于
  "宿主刷新一下界面就把用户输入清了"。现在控件记着上一次应用的元素属性表
  （`PropertyDescriptorBase::equals` 做类型擦除比较），即时值只在**声明本身变了**时才写回：
  计数器标签照常刷新，用户输入不受影响；绑定条目照旧每次推送。用例"重建不会动用户输入"
  （`[textbox]`）同时盯这两半：两个盒子重建后各自保留输入，声明变了的中文标签也已经更新。

### S6.6 既有控件的改造清单

**状态：进行中。** Button、ToggleSwitch 与 TextBox 已按新架构改造完毕，可以当作样板：
状态组（`VisualStateManager`）+ 动画值（`anim::AnimatedValue` 锚点）+ “效果不是属性”的
绘制层（状态蒙版、焦点环、激活指示条）。其余既有控件按下面的顺序收口。

**TextBox（本轮完成）**：`CommonStates`/`FocusStates` 两组并行状态取代原来的
`isPointerOver()`/`isFocused()` 直判；`TextFieldVariant{Filled, Outlined}` 两个 MD3 变体
（填充式 `SurfaceContainerHighest` 容器 + 上圆角 + 底部激活指示条 1→2 DIP，描边式透明底 +
四周 `Outline` 轮廓，两者都用“弱色底 + 聚焦色按进度叠加”代替颜色插值）；禁用态容器 4%、
文字 38%、不画光标；双击选词、三击选整段（连击判定放在控件里：±4 DIP、≤500 ms）。
用例新增 4 例（多击选择的词/段边界、描边式不再画底部指示条、状态组可同时成立、禁用态
不画光标且不收输入），`[textbox]` 共 28 例 258 断言。

**Button（补齐 MD3）**：原来只有一种填充外观，`Button::Variant{Filled, Tonal, Outlined,
Text, Elevated}` 现在按 Material Web v0.192 的令牌逐项落地——容器/标签/轮廓/高度层级都由
变体决定，`Text` 变体的水平内边距收窄到 12 DIP；补上了被漏掉的 `hover-container-elevation`
（填充/色调悬停抬到 level1、抬升式 level1→level2、按下回 level1），阴影按悬停/按下进度在
两级 `ShadowStyle` 之间插值，并且改到容器**之前**绘制（原来画在上层会把按钮涂暗）。
用例用离屏场景断言每个变体的容器色、有无轮廓与阴影、禁用态的 12% 容器，以及 Text 变体窄
24 DIP，`[controls]` 13 例 122 断言。

**Button（按压反馈，本轮完成）**：按下不再叠整块蒙版，而是三件 MD3 反馈一起做——① 形状
形变：圆角从 `corner-full` 收到 `ShapeScale::Medium`（`morph_` 锚定变量驱动 `surface()`）；
② 水波纹：从按压点长出的径向渐变（450 ms 涨满、105 ms 淡入、松开 375 ms 淡出），成长曲线
必须是线性的、半径终点取"实色边正好圈住按钮"，否则头 100 ms 就铺满、和整块蒙版没区别；
松手时先把强度补满（80 ms）再淡出，点得快也能看到；③ 焦点环见下面一条。用例新增"按下变形
并长出波纹""波纹从按压点向中心长""同一帧按下又松开也要有波纹"，`control_states.cpp` 的黄金帧
改成按"纯色/径向渐变"两种填充核对，`ui_states_pressed` 里能直接看到波纹与收紧的圆角。

**焦点环抽出公用实现（本轮完成）**：`StrokeStyle` 新增 `offset`（正外扩/负内缩）——解析
距离场只需判定 `|sd - offset| - w/2`，所以"外扩一圈描边"既不用构造更大的形状、也不用放大
变换，边缘仍按距离场抗锯齿。`detail::paintMd3FocusRing()` 与 `detail::md3FocusRingPulse()` /
`detail::md3FocusRingHide()` 因此成为唯一一份 MD3 焦点环实现，`Button` 与 `ToggleSwitch`
共用（都外扩 3.5 DIP，前者沿容器轮廓、后者沿轨道轮廓），旧的 `detail::paintFocusRing()`
删除。三个坑：① 细线的观感取决于带宽是否落在整设备像素上，半像素对齐会得到"灰边 + 台阶"，
所以外扩量取成让带宽落在整像素上（2..5 DIP）；② 消失**不能只把锚定变量写成 0**——出现是
一段几百毫秒的脉冲，动画还在队列里，下一帧会把值推回去，表现就是"焦点环有时候不会消失"
（快速 tab 掠过、点击途中失焦时最容易撞到）。`md3FocusRingHide()` 用一个零时长动画接管
同一通道，调度器按通道替换旧播放，同时把值落回 0；③ 只用 `Tab` 点亮的环在鼠标按下后应当
消失——按下没有落在 `focusOnPress` 的控件上时，焦点**交回窗口**（`InputRouter` 的
`settleFocus`），与 WPF / Chromium 一致；禁用中的控件则不画环。用例：切换开关的环（几何、
偏移、颜色、失焦消失）+ "脉冲中途失焦不留环"（真调度器，覆盖按钮与开关、禁用后不画环、
按下把焦点交回窗口）+ 黄金帧 `ui_states_switch_focus`、`ui_states_pressed`。

| 控件 | 缺什么 | 为什么要改 |
| --- | --- | --- |
| ~~`TextBox`~~ | ~~状态组、MD3 变体、禁用视觉、双击选词~~ | 本轮完成；余浮动标签、supporting/error text、右键菜单 |
| ~~`Button`~~ | ~~五变体、高度过渡、按压形变/水波纹、MD3 焦点环~~ | 本轮完成；余 leading/trailing icon |
| `ScrollViewer` | 触摸/惯性、按内容重测以避免条厚度的横向裁剪 | 已拆成组合控件（正文容器 + 两根 `ScrollBar`），拖动、轨道翻页、滚轮与键盘的平滑滚动（`smoothScrolling` 开关，框架能力）已落地 |
| ~~`VectorImage`~~ | ~~声明式注册~~ | 元素改为自带挂载工厂后，`Element(VectorImage())` 直接可挂载；"每个公开控件都能从元素挂载"的用例守着这条不变量 |
| `Border` | 悬停抬升动画 | elevation 是静态值；MD3 Card 的 hover 需要抬升过渡（卡片语义已由独立的 `Card` 控件承担） |
| `TextBlock` | 富文本 run、超链接、可选中文本 | 单一样式整段；分色/加粗混排与链接都做不了 |
| `Image` | 占位与失败态、`Stretch` 之外的 `Tile` 校验 | 现在解码失败就是空白，没有占位骨架 |
| 布局容器（`Stack`/`Grid`/`Dock`/`Canvas`/`Wrap`） | 布局动画（`Spacing` 变化的过渡） | 功能完整，优先级最低 |

配套的框架缺口（改造时一并补）：

- ~~`PointerEventArgs` 没有点击次数~~：已在 `TextBox` 内按时间与落点自己判，平台层保持
  “只翻译消息”；其它控件若要多击再抽成公用工具。
- 上下文菜单还没有控件，TextBox 的右键菜单要等 `Menu`/`Popover`。
- ~~MD3 焦点环是框架实现~~：已连同 `md3FocusRing*` 一起搬进 md3 包
  （`src/style/md3/visuals/focus_ring.hpp`）。框架侧不再有任何"焦点环"概念——
  `include/jewel/ui/control_paint.hpp` 现在只剩主题无关的前景解析与动效换算，其它包
  想怎么画焦点环就怎么画。
- ~~`ScrollViewer` 的平滑滚动~~：已落地，而且是框架能力、不是设计包的——正文容器用一条
  常驻的跟随动画把偏移按指数逼近累加的目标（`smoothScrolling()` 开关一关就退化成即时滚动），
  设计包只管画条。附带修掉一个框架缺口：调度器原来不会在动画开始时唤醒帧驱动，动画只在
  别的输入带来一帧时才推进。

### S6.6.1 控件视觉实现迁入设计包

**状态：已完成——六个会画东西的标准控件全部迁移（`Button`、`ToggleSwitch`、`CheckBox`、
`TextBox`、`TextBlock`、`ScrollBar`），`src/ui` 里不再有任何主题专属的绘制或令牌。**

**新增控件（S6.6 之后）**：`CheckBox` 是第一个按这套架构**从零新增**的控件，`RadioButton`
第二个，`ProgressBar` 第三个，`Slider` 第四个，`ProgressRing` 第五个，`Card` 第六个（第一个
纯容器），`ToggleButton` 第七个（第一个派生自另一个控件），`Chip` 第八个（第一个"自己的
外观 + 与别的控件共用交互反馈"），可以当模板看：控件只放
语义（三态循环/组内互斥、点击/空格/回车、范围与取值、命令、标签排版缓存），方框、对勾、
圆圈、圆点、状态层、轨道、指示条、拇指、焦点环全在 `src/style/md3/visuals/*_visual.cpp`；
`*Visual::leadingWidth()` 让控件知道该给标签留多少宽度，`labelStyle()` 让包决定字体与颜色
——排版仍在控件里，因为它是命中与缓存的依据。用例覆盖点击/键盘/禁用/三态循环/组内互斥/
程序化写入不回调，以及状态组驱动的方框填充、圆点生长、状态层强度与不确定态。

三个范围型控件（`ProgressBar`、`ProgressRing`、`Slider`）的取值语义只有一份实现：
`src/ui/controls/range_util.hpp` 里的 `clampToRange`/`normalizedProgress`/`writeRangeMinimum`/
`writeRangeMaximum`。控件只留自己的属性键与失效路径——公开 API 不因此改变，所以没有把
`RangeBase` 提成基类（那会把 `MinimumProperty` 这类键搬到基类上，是另一件事）。

`RadioButton` 的组由控件自己算，不需要额外的组对象：`groupName()` 为空时同一父控件下的所有
无名单选按钮成一组（嵌套容器各自成组），非空时从树根扫出同名的那几个，可以跨容器；改名或
移动后"组内最多一个选中"会立刻重新成立。点已选中的那一项不会取消（单选没有"空选"这个结果），
上/左与下/右把选中挪一格并把焦点一起带走。

`ProgressBar` 是第一个**不交互**的移植样本：没有状态组、不可聚焦（`focusable(false)`），
控件只维护 `minimum`/`maximum`/`value` 并把它们归一化成 `progress()`，轨道厚度与不定态的
循环都在包里。不定态因此成了"包的能力"的第一个例子：`stateChanged()` 里起一段
`.forever()` 动画写到自己的锚定变量上，关掉时用零时长动画替换同一通道——框架侧只出时钟。

这里踩到一个框架级顺序问题：**挂载时属性先于父节点写入**（协调器建好控件、写属性，最后
才把整批子控件挂上父节点），那一刻树上还没有窗口、也没有时钟，于是"没有终点"的循环动画被
`Control::animate()` 直接丢掉，而之后没有任何状态变化会再叫一次 `stateChanged()`——不定态
就永远停着。修法是让外观实现在**绘制**时检查一次（画到屏幕上时一定已经有父节点），循环不在
跑就补上；`stateChanged()` 里那条路径保留，用于运行中切换不定态。

不定态的运动也返工过一次：起初拆成"长出来 / 整段右移 / 缩没"三段各自缓动，每个接缝都把
速度降回 0，看起来一顿一顿（1.8 s 里卡三下）。现在两个边缘都由"匀速中心线 + 正弦起伏的半宽"
推出来，速度处处连续；再叠一条错开半个周期、同色的跟随条，任何时刻轨道上都至少有一段在动。

`Slider` 是第一个**拖拽型**的新控件，它把"指针 → 取值"的换算交给包：`SliderVisual::geometry()`
给出轨道与拇指，控件按轨道算比例，因此拖到哪儿、画到哪儿、值就是多少，三者不会脱节（与
`ScrollBarVisual::geometry()` 同一个取舍）。值不做过渡——拇指必须严格跟手，可动画的只有悬停、
按下与焦点三层。指针移动事件不带按键，因此移动分支必须排在"只认左键"的判断**之前**（这点
踩过一次：拖动完全没反应，值只在按下那一刻对）。

`ProgressRing` 是第一个**用描边画弧**的新控件：轨道是一圈描边椭圆，指示弧是"同一条整圈椭圆
+ 虚线遮罩"——虚线沿轮廓的弧长从 12 点起顺时针计，一段实线接一大段空隙就是一段弧，两端各补
一个圆点当圆头。弧不画成 `PathShape`，是因为路径必须先在 CPU 侧展平、烘成距离场贴图再画，
那段贴图在旋转时每帧都要重烘、边缘还会爬；用虚线的写法几何每帧都不变（永远是一条整圈椭圆），
动的只有相位与长度两个实例参数，着色器按解析距离场一次抗锯齿。不定态沿用进度条学到的两条
教训：循环在**绘制**时补起（挂载时没有时钟），运动不拆成"各自缓动的一段一段"。节奏直接照
material-web 的 `circular-progress`：弧长 10°↔270° 一个来回 1333 ms、两段各走标准缓动
`cubic-bezier(0.4, 0, 0.2, 1)`；弧起点每 1333 ms 再漂 216°；整体每 1568 ms 匀速再转一圈。
三样取 26660 ms 作公共周期（20 个来回、5 次漂移 5400°、17 圈 6120°），因此只需要一条 0→1 的
线性相位，接缝处位置与弧长都回到原样。

这个控件顺手揪出两个渲染侧的老毛病。

一是 `Path::stroked()` 的接缝：椭圆路径展平后终点与起点差几个浮点尾数，那个"几乎重合"的点在
接缝处造成一个近似 180 度的反向顶点，内侧偏移线按斜接求交就甩出一根几十倍长的尖刺。平时看
不出来——不带裁剪时圆环走的是片元着色器的解析描边；一进滚动容器，`SceneComposer` 为了与裁剪
求交必须先把描边展开成填充路径，尖刺就露出来了：圆环右边缘那根贯穿页面的竖直细线。修法是
闭合轮廓的接缝点先丢掉（闭合本来就已经隐含了它）。

二是"剪刀矩形"被当成了真裁剪：`clipShapes` 里为空的条目表示这一层只用矩形裁剪（`clipToBounds()`
与滚动视口都是这一种），可代码只判断容器非空，于是所有带矩形裁剪的描边都被展开成填充、再和
空形状"求交"——白算一遍布尔与展平，还把解析描边换成了烘出来的贴图：弧因此又慢又毛，旋转时
边缘还在抖。现在只有"真的在裁剪"（或有非空的裁剪形状）或路径形状才展开，矩形裁剪交给条目
自带的 `clip` 剪刀矩形。

`Card` 是第一个**纯容器**的新控件，也是这套架构里最简单的形状：`ContentControl` 提供内容
与内边距，卡片只多一个样式名。它刻意**不做**可聚焦、不建状态组、不碰指针与键盘——容器不是
按钮，点它不该有反馈，Tab 也不该停在它上面（构造时 `focusable(false)`）。外观实现只有
`measure`/`stateChanged`/`paint` 三件事，`stateChanged` 是空钩子：契约保留它，是为了将来加
悬停抬升时不必改接口。三种样式（`filled`/`elevated`/`outlined`）的容器色、1 DIP 的
`outline-variant` 轮廓与 level1 阴影全部来自主题令牌，控件里没有颜色字面量。16 DIP 的内容
内边距走 `Widget::padding()`，因此可写、可绑定，布局不需要另外记住一份。用例覆盖内边距并入
期望尺寸、不可聚焦，以及三种样式各自的填充色、轮廓与阴影条目。

`ToggleButton` 是第一个**派生自另一个控件**的新控件：它继承 `Button` 的标签、样式名与内边距，
只加一个勾选状态。派生带来的两个坑都值得记下来。一是**工厂**：`JEWEL_INSTANCE_FACTORY` 造的是
**声明它的那个类型**，子类继承来的工厂造出来的是基类，元素快照按"工厂类型与元素类型不符"把它
丢掉，于是挂载出来会静默变成普通按钮——所以派生控件必须自己写一行 `JEWEL_INSTANCE_FACTORY`
（`include/jewel/ui/controls/toggle_button.hpp`），"每个公开控件都能从元素挂载"的用例守着这条。
二是**输入语义只有一份**：`Button` 把三处外观通知收成受保护的 `visualStateChanged()`/
`visualPressed()`/`visualReleased()`，`performClick()` 也变成虚函数，`ToggleButton` 只覆盖
这几处与 `measure`/`paint`/`surfaceGeometry`，悬停、按下、焦点、点击判定、空格与回车全部复用
基类，不必像 `CheckBox` 那样复制一遍指针分支。程序化写入 `checked(bool)` 与 `IsCheckedProperty`
只改状态不回调，回调只在用户操作（点击、空格、回车）之后来——这条与 `CheckBox` 一致，模型同步
因此不会绕回来再触发一次。

外观同理，**不重复画一遍**：MD3 包的 `ToggleButtonVisual` 在构造时建一份 `createButtonVisual()`，
把 `ToggleButtonView` 逐字段翻成 `ButtonView`（两份快照只差 `checked`），`measure` /
`surface` / `stateChanged` / `paint` / `pressed` / `released` 全部转发。勾选映射到按钮已经实现
的两个样式名——未选中 `"outlined"`（透明容器 + 1 DIP `outline` + `primary` 标签）、选中
`"tonal"`（`secondary-container` + `on-secondary-container`，无轮廓）——因此悬停/焦点状态层、
按下的水波纹与圆角形变、焦点环、禁用 alpha 全部由按钮实现给出，切换按钮不可能再与按钮漂移。
早先那版自己按令牌画容器与 12% 按下蒙版，结果是悬停、按下、焦点环与禁用 alpha 逐个跟不上
按钮；现在由"同一状态下两边的绘制条目逐条相同"的用例守着。代价是勾选不再按进度插值（换样式名
是硬切），以及调用方显式写的 `variant()` 不参与（MD3 只有一套切换按钮外观，沿用会让两个状态
画成同一个容器）。

`Chip` 是第二个派生自 `Button` 的新控件，也是第一个**外观必须自己写、交互反馈却能共用**的：
芯片的几何（32 DIP 高、8 DIP 圆角、16 DIP 横向内边距）、令牌（未选中 `surface` + 1 DIP
`outline-variant`、选中 `secondary-container` + `on-secondary-container`）和标签前的 16 DIP
对勾都和按钮不同，整份转发会画出药丸形按钮；但悬停 0.08 / 焦点 0.12 的状态层、按下 12% 的
水波纹、焦点环脉冲与动效 token 又必须与按钮**逐值相同**。复制一遍令牌数学就是切换按钮段落里
批评过的那种漂移（改一处、漏一处），因此把这些锚定变量与三段绘制从 `button_visual.cpp`
抽成 `src/style/md3/visuals/interaction_feedback.{hpp,cpp}`，按钮与芯片都持有同一个
`InteractionFeedback`；"蒙版 8%、波纹 12% 与按钮相等"的用例守着这条。两个样式名的**行为**
也不同——`"filter"` 可切换、默认的 `"assist"` 只触发点击——而"能不能切换"包表达不了，因此
这是框架唯一认识的芯片样式名，其余名字仍原样交给包；assist 芯片即便被程序化写入勾选也不画
选中态（模型里多余的值不该改外观）。对勾是包里的 `PathShape` 常量而不是资源或图标系统：
芯片不该因为缺一张图而画不出来。

`SegmentedButton` 是第一个**一个控件拥有多个逻辑子项**的新控件：N 个段没有一个是独立的
控件，整条只有一个焦点停靠点。这一条决定了三处实现。其一，段不是挂载的子控件，`measure()`
量的不是子控件而是包按标签算出来的宽度（与芯片"量**挂载的**子控件"相反），因此 `items` 与
`IsSelectedIndexProperty` 的失效通道都是重新测量——选中段多画一个 16 DIP 对勾，宽度会变；若只
重绘，按元素属性写进来的选中下标会量出偏窄的宽度，对勾就会挤进相邻段。其二，状态是**带
下标**的：同一时刻"第 2 段悬停、第 1 段按着"用单个"当前状态"的枚举表达不了，所以控件不建
`VisualStateManager`，只记选中 / 悬停 / 按下三个下标，快照里也是下标；悬停段靠 `Move` 事件
维护（路由器只在控件之间发 Enter/Leave，同一控件里换段只有 `Move` 会告诉我们），命中靠包给
出的 `segmentAt()`，控件不再自己算一遍标签宽度。其三，**共享边只能画一次**：段与段之间是 1 DIP
`outline`，若每段四周都画，分隔线会变成 2 DIP；因此内部边只由左边那一段的右边画一次，第
一段补左边、最后一段的右边就是外沿。两端的 `corner-full` 与内部的直角靠 `rectShape` 的逐角
`CornerRadii` 表达（40 DIP 高 → 外沿 20 DIP、内部 0），焦点环沿整条控件的轮廓而不是按段
断开。对勾从 `chip_visual.cpp` 里抽成了 `check_mark.{hpp,cpp}`，两个控件共用同一份路径，
没有复制。

`IconButton` 是第三个派生自 `Button` 的新控件，也是第一个**内容是挂载子元素而不是文本**
的：图标（通常是 `VectorImage`）通过 `content(Element)` 挂进来，控件按**挂载的子控件**
测量再加 8 DIP 内边距（芯片那条教训的延续：元素通道的 `content()` 在挂载后是空的），
24 DIP 的图标因此得到 40 DIP 见方的容器；`arrange()` 再按子元素自己的期望尺寸居中，
而不是撑满内边距盒。这里踩到一个真问题：子控件默认也是命中目标，按在图标上时事件
到不了按钮的 `Target` 阶段，点击完全没反应——所以 `arrange()` 里把挂载的图标设成
`hitTestVisible(false)`，指针语义仍然只有按钮这一份。图标颜色走一条新加的最小契约：
`IconButtonVisual::iconColor()` 给出当前样式该用的颜色，控件在绘制前写进子图标的
`currentColor`，页面因此不必按样式名再抄一份令牌，图标也不会与容器各写一套色。

选中映射返工过两次，第二次挖出的其实是一个**场景缓存的老 bug**。第一次是 `"filled"`/
`"tonal"` 判成"MD3 只有一套容器令牌、切换由回调表达"，按下去毫无变化，等于控件坏了；
按 Compose 的 `*IconToggleButton` 令牌表（与 m3.material.io 的 icon button 规格同源）
补上未选中/选中两套颜色之后，仍然报"两个形态切换，总有一个状态没有波纹没有变色"——
实机渲染里 `"filled"`/`"tonal"`（不透明容器）悬停与按下只剩圆角边缘一两个单位的抖动，
而 `"standard"`/`"outlined"`（透明容器）整圈都在变，widget 层的显示列表里却明明白白有
那条 8% 蒙版。用"复用同一个 `SceneComposer` 连画两帧"的黄金用例复现后真相是：
`TreeVisitor::endSubtree()` 只要片段的起点落在可变尾部**之内**就调用 `sealTail()`，而
`sealTail()` 冻结的是**整条尾部**——子控件（图标）的片段因此把祖先先画进去的容器也冻了
进去；下一帧拼接这块片段时，祖先的容器被**再画一次**，正好压在悬停蒙版上。有子控件的
控件才踩到，所以纯按钮看着一直正常，图标按钮的 `"filled"`/`"tonal"` 永远没反馈。修法是
只在片段起点**正好等于**尾部起点时才冻结，其余情况按区间复制（`copyRange`），并留下那条
复用合成器的回归用例。

顺带把绘制收拢成"整份转发、配色只给令牌"：MD3 的 `IconButtonVisual` 现在持有一个
`createButtonVisual(host)`，`surface()`/`stateChanged()`/`paint()`/`pressed()`/
`released()` 全部转发，8% 蒙版、12% 波纹（从按点长出来）、焦点环脉冲、按压圆角变形与
禁用 alpha 于是只有 `button_visual.cpp` 一份实现。配色不能跟着按钮变体走（`filled` 的
未选中档、`tonal` 的选中档在按钮变体里根本没有），因此 `ButtonView` 多了一个 `palette`：
容器、内容、轮廓各一个可空令牌，一旦有值就替换变体自带的这三样（状态层跟着内容色走，
"蒙版与图标同色"自动成立）。图标按钮据此给出完整令牌表——`filled` 未选中
`surface-container-highest`/`primary`、选中 `primary`/`on-primary`；`tonal` 未选中
`secondary-container`/`on-secondary-container`、选中 `secondary`/`on-secondary`；
`standard` 没有容器，选中只把图标换成 `primary`；`outlined` 未选中透明 + `outline`，
选中 `inverse-surface`/`inverse-on-surface`。回归用例逐个样式断言未选中与选中的容器、
图标、轮廓，并在实机渲染里对四种样式各量"悬停与按下必须改变容器内部，且蒙版在容器两侧
对称"——只画到边缘就会失败。

`Divider` 是第一个**纯装饰**的新控件：不可聚焦、不建状态组、`hitTestVisible(false)`，因此
它不挡指针、也不进 Tab 序列。它的契约因此也是最小的——`DividerVisual` 只有 `measure()` 与
`paint()`，连 `stateChanged()` 都没有（卡片留着那个钩子是为了将来的悬停抬升，分隔线没有
可动的状态）。真正的取舍在度量上：期望尺寸只在线**延伸方向以外**的轴上给值（横线给
`{0, 线宽}`），横向长度交给对齐去撑；这样放进了 `Column` 的横线自然通栏、放进 `Row` 的
竖线自然贯通，而写死 `width()`/`height()` 或改对齐也照样生效。样式名只解释两个：
`"full"` 与 `"inset"`（两端各 16 DIP）；其余内缩交给 `inset(Thickness)`，横线读左右、
竖线读上下——**写全 0 是"不内缩"，与没写不同**，因此控件多带一个 `hasInset()` 让快照能
区分这两件事。线是方头矩形而不是圆角形状：1 DIP 的圆角矩形两端会被圆弧吃掉半个像素，
看着像虚线。`measure()` 不看 `available`：分隔线没有"内容想要多宽"这回事。

`Repeat` 是第一个**不是控件**的新 UI 节点：它要跟着数据变，而数据在控件外面的
`ObservableCollection` 里。做成控件就得"数据变了通知控件"，那条通知要跨过整个框架；做成
`Component` 则天然有"重建"这条路——`build()` 每次返回一个包着全部行的 `Column`。两处坑：

1. **数据源必须是属性键**。`Element` 只携带属性（构造器/成员变量都不进快照），
   `Element(Repeat().source(...))` 里唯一能传过去的就是属性。而 `makeProperty()` 的 applier
   每趟协调都无条件 Write，所以"同一份声明"每帧都会写 `SourceProperty`——`ItemsSource` 因此定义
   `operator==` 比**身份令牌**（复制共享、重建必不同），`writeSource()` 里再比一次直接返回。
   没有这一步，每帧都会重新订阅并重建全部行，滚动位置和动画全丢。
2. **嵌套组件没人泵**。`present()` 原来只问根组件"要不要重建"，`Repeat` 在页面里层，一辈子
   等不到。新增 `Reconciler::pumpRebuilds(root)`：先序遍历整棵树把待重建的组件都重建掉。
   只在真要出帧时跑，O(节点数)，与随后的布局同阶。

行的复用交给协调器：行带 `Key << id` 按 key 匹配，插入/删除/重排不重建没变的行（选中态、
动画、滚动位置都留着）；不带 key 按位置匹配，数量不变时改属性。数据源捕获的是集合的引用，
集合必须活得比重复器久；集合变更只请求重建、不驱动帧，所以在事件回调里改最省事（那一帧
本来就要出）。

`ListItem` 最初曾**继承 `Button`**，后来按评审纠正为**继承 `ContentControl`**（与
`RadioButton` 同一路子）：列表项概念上不是按钮，继承 Button 会把按钮的 `text`/`variant`/
按钮外观等表面 API 一并带进来，还会为每个列表项多建一份用不上的 `ButtonVisual`。现在
悬停、按下、点击、空格/回车、焦点停靠、命令、水波纹行为由 `ListItem` 自己实现（两组
状态 + `VisualStateManager`，只在状态变化时把快照交给 `ListItemVisual`），`body()` 直接
走内容控件的子元素通道。两个归属决定值得记下来：

1. **文字由外观实现排版，前置内容是挂载的子控件**。三档字号（`body-large`/`body-medium`/
   `body-small`）、行高与基线是成组绑定的，拆成三个 `TextBlock` 等于让页面自己拼行高；
   而图标、头像必须是页面自己的资源，只能挂子控件。于是 `content()` 就是前置槽，控件把
   子控件摆进实现给出的 `leadingBounds()`——内边距、槽宽、行高只有包里那一份定义，两边
   不会各算一遍。实现还要能回答"文字从哪儿开始排"，因此快照里带 `hasLeading` 与
   `leadingSize`：没有前置内容时不能白留 56 DIP 的洞。
2. **选中是声明、不是点击的副作用**。单选还是多选属于页面，控件只把 `SelectedProperty` 画出来。
   这与 `ToggleButton`/`Chip`（点击即切换）刚好相反，是刻意区分的：列表项的点击通常也
   意味着导航或"选中这一项"，而选中规则在页面手里。

行高是 MD3 直接规定的容器高度（单行 56 / 两行 72），不是"文字高 + 内边距"算出来的——
标题 24 DIP 的行框加上下各 8 只有 40，算出来的行会比规范矮一截。焦点只画 12% 的焦点
状态层、不画外扩的焦点环：整行通栏，环画到行外会被列表裁掉。

`List` 一开始做成了"容器"：`Panel` + 自有 `ListVisual` + 在测量里扣出分隔带 + 方向键漫游，
另有一个独立的 `VirtualList` 负责虚拟化。**这个拆法是错的**，后来整个推翻了（推翻过程见
下面"虚拟化并入 `Repeat`"）。正确的模型是 WPF 那个：

- `Repeat` 只负责**排列**子控件——摊哪几行、摆在哪种容器里；
- **虚拟化是"项布局"的一种性质**，不是另一个控件：`itemsLayout` 选 `Virtual` 就只建可视
  范围，换成 `Wrap` 就失去虚拟化（折行本来就要知道所有行的宽度）；
- `List` 只是 `Repeat` **加上选择**：选中、行激活、方向键漫游。

于是 `List` 是 `Component` 而不再是 `Panel`，`VirtualList` 与 `ListVisual` 整个消失。
两个决定值得记下来：

1. **虚拟化只能落在构建期**。协调器在布局**之前**就把元素变成控件，面板没有办法在
   `layout()` 里"按需再造一个第 i 项"——框架里没有 `IItemContainerGenerator` 的等价物。
   所以虚拟化只能是 `build()` 里的一次算术，由 `pumpRebuilds()` 在出帧前跑完。
   这也解释了为什么"能声明子控件（`Panel`）"与"能虚拟化（`Component`）"在今天的框架里
   互斥，以及为什么 `List` 最终选了后者：让列表能装几万行，比让页面直接在列表上挂子控件
   更值钱（静态几行用 `rowsSource({...})` 包一层就够）。
2. **行状态由控件注入**。选中态、分隔线、激活命令都是 `List::decorateRow()` 写进行元素
   的属性/命令，行本身只负责把 `SelectedProperty` 画出来。这样"选中"跟着**第几行**走而不是跟着
   某个控件实例走：虚拟化窗口挪开再挪回来，第 500 行的选中态还在。

**分隔线改画在行内部**。原先的想法是"控件在测量里扣出一条 1 DIP 的带子，包把线画在带子
中间"——这在单一布局下没问题，但换成折行或虚拟化之后每种布局都要各自记得留带子。改成
`ListItem` 在行底画一条内缩 16 DIP 的 `outline-variant` 线（`ShowDividerProperty`）就简单多了：
线不占高度，`spacing` 只有一笔账，三种布局共用一份逻辑。代价是 `ListView`/`ListVisual`
这层外观契约跟着消失——列表确实没有需要包决定的东西了。

漫游的边界也值得记下来：**跑到头不处理事件**（`handled` 留 `false`），于是外层
`ScrollViewer` 还能用方向键继续滚——列表把方向键"吃掉"的话，滚到最后一行页面就卡住了。
候选是"可见且可用的可聚焦**后代**"，所以 `List > Repeat > 行` 这种三层结构照样能走；
焦点不在列表里时列表不动手，这一下可能属于页面别处。

最后补了 `ScrollViewer` 的 bring-into-view：焦点变化时把获得焦点的后代换算到正文坐标，
越界就滚到刚好露全。没有这一步，键盘漫游到视口之外时焦点环会"跑到看不见的地方"——
这是漫游能不能用的前提，不只是列表的装饰。

虚拟化并入 `Repeat` 的**过程**值得记下来，因为它是一次架构纠正：最初按"两个控件"实现
（`List` 装页面声明的子控件、`VirtualList` 装数据源按窗口生产的行），理由是"两者的取舍
不同，合成一个等于让每个列表都背着一套'我这行多高'的分支"。审阅时被指出这正是 WPF 早就
解决的问题：`ListBox` 与 `ItemsControl` 的差别只有"能不能选中"，而虚拟化是 `ItemsPanel`
（项布局）的性质。照这个模型重做之后，"我这行多高"只是 `itemsLayout` 的一个输入，不是
控件的一个分支——`Repeat` 里没有一处 `if (virtualized)` 决定语义，只有"选哪个容器、建哪
几行"两件事。

四个决定值得记下来：

1. **`itemsLayout` 有一档 `Auto`**。默认值不是"永远虚拟化"，而是"信息够了就虚拟化"：
   有固定行距（`itemExtent > 0`）或估计行高（`estimatedItemExtent > 0`）且能找到宿主
   视口 → `Virtual`，否则 `Stack`。于是页面写 `.itemExtent(56.0f)` 就白拿虚拟化，不写
   就老老实实全量摆开；显式要求 `Virtual` 时进入虚拟化，没给行距则走变高模式（见下）。
2. **固定行高模式的窗口靠算术算，不靠测量**。`firstVisible = floor(offset / itemExtent)`，
   窗口是一屏 + 半行 + 上下 overscan。因此 `itemExtent` 是**行距**而不是提示：行自己量得
   更高就会压到下一行。这是 Flutter `itemExtent` 的同一句话；变高行则另有一套估高 +
   实测缓存 + 前缀和定位（后来补齐，见下）。
3. **画布撑到全量高度**。行绝对定位在 `index * itemExtent` 上，画布 `minHeight = total *
   itemExtent`。于是滚动范围、滚动条长度、`scrollTo` 的语义与"全都建了"一模一样——虚拟化
   只省实例化，不改可见几何。这条让测试能直接断言 `scrollExtent == count * extent`。
4. **可见窗口的变化要有通路**。滚动只重排、不重测，因此"滚到哪儿"从来不会让内容变脏；
   虚拟化容器于是收不到任何通知。补的是 `Widget::onViewportChanged()`：正文容器在**偏移
   或视口尺寸真的变了**时回调一次，容器据此重算窗口并请求重建。它发生在输入与动画之后、
   `present()` 之前，所以重建 → 布局 → 绘制在同一帧完成，滚动时不会出现"内容动了、行还没
   建"的一帧空白。容器侧还做了一次去重：新窗口和上次构建的相同就不重建——一帧里滚几个
   像素不该重来一趟。

行元素的 `Key << id` 是复用的关键：窗口挪动时重叠的行按 key 匹配，滚出去的卸下、滚进来的
新建，中间那些原样保留（悬停、动画、选中态都留着）。不带 key 也能用，只是每次窗口挪动都
换一遍控件状态。

还有一处和"画布定位"配套的细节：`Canvas` 从不拉伸子元素（绝对定位就该如此），所以行元素在
构建时被加上 `minWidth(视口宽度)`。宽度必须写进**测量**，不能等排好之后按槽位裁——`ListItem`
这类控件测量时就要知道自己能占多宽，文字布局、尾部文本位置、选中容器画多宽都跟着它走。
第一版漏了这一步，行于是按自己的内容宽度排（一个 `ListItem` 只有文字那么宽），视觉上就是
"列表项不撑满列表"。视口宽度变化同样进窗口的比较，因此滚动条出现或消失、窗口缩放之后
下一趟重建就带上新宽度。

还没做：粘性分组头、焦点走到窗口外时的自动滚动（变高行后来已补，见下）。第三个要和
`List` 的漫游合起来设计——`ScrollViewer` 的 bring-into-view 目前只负责"把焦点行滚进视口"，
不负责"没了就建"。

**后来补的三件事（现有实现以 `VirtualRowsPanel` 为准）**

上面写的"窗口靠算术算、构建期算完就行"是第一阶段。真正的滚动位置只有布局跑到那里才知道，
所以窗口现在算在 `VirtualRowsPanel::measure()` 里：面板按当下偏移与视口算出窗口、挂载进来
的行、把滚出去的行收进回收池——**行的生产就发生在布局期**，`Repeat::build()` 只产出这一个
面板。与之配套的三个坑：

1. **无界视口会长成"内容那么大"**。`Column > ScrollViewer` 里线性面板按无界主轴测量子控件，
   视口拿不到高度，于是 5000 行全被实例化。正文容器现在自己借一屏（祖先视口 → 根控件边界），
   并把"这一趟是否真的借到了"记下来：第一趟借不到、排列完才借得到时，主动让测量失效一次，
   否则测量缓存会把这个错误尺寸永久留住。
2. **回收池里同一个控件只能有一份**。类型不符时当场回收一次、收尾循环又回收一次，同一个
   控件就被两个槽位同时取走——用户看到的就是"顺序乱、内容重复"。
3. **复用行必须连绘制一起失效**。`Button::writeText()` 原先只 `invalidateMeasure()`，而绘制
   列表按 `(paintVersion, arrangeVersion, 尺寸, DPI)` 缓存：复用的行换了下标却不改尺寸，
   缓存继续命中，屏幕上永远是上一行的字——这是"全是重复"的真正来源，比回收池那条更隐蔽。
   定位手法也很有效：先把 `takeFromPool()` 改成永远返回空（等于关掉回收），画面立刻正常，
   就能确认"问题在复用路径"而不是数据/布局；再逐层加日志确定是模型错还是画错——模型
   （`children()` 里的 key/文本/坐标）全对、屏幕却是旧行，就只剩绘制缓存一条路。

**ItemTemplate、自定义 ListItem 与变高虚拟化（后续）**

`NavigationView` 之前需要先把列表基础打牢，这一轮补了四件事：

1. **ListItem 改为继承 ContentControl，并支持整行自定义正文**：与 `RadioButton` 一样由控件
   自己管理悬停/按下/焦点/选中状态、点击、空格/回车、命令与 `onClick`（不再继承 `Button`）；
   选中作为独立的 `SelectionStates` 视觉状态组（`Unselected`/`Selected`），`selected()` 与
   `List` 写入的 `SelectedProperty` 都会通知 `ListItemVisual::stateChanged()`；
   `body(Element)`（以及 `CustomBodyProperty`）把默认的前置槽 + 三段文字换成任意子元素；
   `ListItemView` 增加 `customBody`，MD3 实现只在自定义模式画容器、状态层、水波纹、焦点层与
   分隔线，正文由子控件自己画，行高为 `max(56, 正文高)`。正文子树不参与命中与焦点（整行仍
   是一个可交互控件，Tab 只有一个停靠点）。列表项因此既保留默认 MD3 外观，又可以完全自定义。
2. **List 的任意行包装**：`decorateRow()` 遇到非 `ListItem` 行时先套一层 `ListItem` 外壳
   （`body(原行)`，保留原 `Key << id`），再注入选中态、分隔线与激活命令。`TextBlock`、
   `Card`、不同条目返回不同类型 Element 都能统一选中、激活、漫游并画分隔线；直接返回
   `ListItem().body(...)` 则省掉外壳。
3. **模板式数据源接口**：`Repeat`/`List` 增加 `source(ObservableCollection<T>&, Factory)`
   重载，等价于 `source(itemsSource(items, factory))`，作为 WPF `ItemTemplate` 风格入口；
   对 `List` 而言，工厂返回的 `Element` 就是每一项 `ListItem` 的 `body`（列表负责建立
   `ListItem`），工厂返回任意 `Element`，因此异构类型与不等高行是同一套机制。
4. **变高虚拟化**：`itemExtent > 0` 保持固定行高算术（既有几何与测试不变）；没有 `itemExtent`
   时 `VirtualRowsPanel` 走变高模式：`heights[]` 缓存实测高度（未知项用
   `estimatedItemExtent`，默认 56 DIP），`offsets[]` 维护前缀和，窗口用
   `upper_bound`/`lower_bound` 定位；每趟 `measure()` 按 `Size{width, infinity}` 实测当前
   窗口并更新缓存，若实测比估计矮/高导致窗口偏移或覆盖不足，同一趟测量里迭代调整（有界
   轮数 + 倍增扩窗）。`Repeat::resolvedLayout()` 不再把显式 `Virtual` 因缺 `itemExtent`
   降级为 `Stack`；`Auto` 则在 `itemExtent > 0` 或 `estimatedItemExtent > 0` 且有视口时
   选 `Virtual`。顺手修了面板内容代数的老问题：`writeGeneration()` 现在会置 `contentDirty_`
   并清空实测缓存，源结构变化即使窗口不变也会重新绑定并重测。

配套测试在新文件 `tests/unit/ui/list_template_tests.cpp`（组 `[listtemplate]`），覆盖
ListItem 自定义正文、List 包装任意行后的选中/激活/高度、模板重载的异构不等高摆放、
变高虚拟化的按需测量/滚动/选中保持，以及显式 `Virtual` 无行距时的默认估计。

**SplitView（NavigationView 之前的基础容器）**

WinUI 语义的 `SplitView`：`Overlay`/`Inline`/`CompactOverlay`/`CompactInline` 四种模式 ×
左右贴靠，`openPaneLength` 320 / `compactPaneLength` 48；面板与内容各占一个 `PageHost`
槽（面板收起只折叠宿主、不卸载内容），浮层打开时模板里的遮罩部件接住点击并在 `Esc`
气泡时收起，用户收起才触发 `onPaneOpenChanged(false)`，程序化写入不回调。控件用
`ControlTemplate`（`SplitViewStage` 根 + 内容宿主 / 遮罩 / 面板背板 / 面板宿主）把内部
部件藏进模板，避免被外部元素协调清掉；面板背板作为独立部件位于遮罩与面板内容之间，
浮层时不会被内容盖住。MD3 外观为 `SurfaceContainerLow` 面板 + `OutlineVariant` 内缘线 +
浮层 level1 阴影 + 32% Scrim。测试 `tests/unit/ui/split_view_tests.cpp`（组 `[splitview]`）。

**SplitView 的完善（开合动画与手动核对页）**：`isPaneOpen` 变化时用
`anim::AnimatedValue<float>` 跑 0..1 的打开进度（打开 `StandardDecelerate`、收起
`StandardAccelerate`），面板宽度在收起宽度与 `openPaneLength` 之间插值、内嵌内容区随之
连续让位，浮层遮罩透明度按 `SplitViewView::reveal` 淡入淡出；动画期间逐帧重新测量，无时钟
或 `motionScale() == 0` 时直接落到终值。顺带修了模板根只认 `SplitViewStage` 的硬编码
（现在按通用模板根布局），并让 `enabled(false)` 时遮罩不可命中、`Esc` 不收起；
`control_gallery --splitview` 增加模式/贴靠/开合切换的手动核对页。

**SearchBox（NavigationView 之前的输入控件）**：新增 `SearchBox`（`include/jewel/ui/controls/
search_box.hpp` / `src/ui/controls/search_box.cpp`）：胶囊容器 + 单行文本编辑 + 前置搜索图标 +
有文本时出现的清除按钮。文本编辑交给内部私有 `TextBox` 子类（`"bare"` 变体只画正文，不画
容器/状态层/指示条）；`SearchBox` 自身 `focusable(false)`，焦点落在子文本框上，点击图标、
清除按钮或留白会显式把焦点交给它。程序化 `text()`/`clear()` 走属性通道但不触发
`onTextChanged`；用户键入/删除/撤销/输入法/清除按钮/Esc 清空触发 `onTextChanged`；Enter、
小键盘 Enter、`applyCommand` 或 `submit()` 触发 `onSubmit`；回调经 `SearchBoxPayload`
穿过 `Element` 快照。清除按钮按下并松开在同一按钮内才清空一次，拖出松开不清空且保留焦点；
禁用时透传禁用子文本框并吞掉指针/键盘。契约追加 `SearchBoxView`/`SearchBoxVisual`/
`createSearchBoxVisual()`，MD3 实现 `search_box_visual.cpp`：高 56、最小自然宽 240、胶囊
`Full` 圆角、`SurfaceContainerHigh` 容器（描边变体透明 + 1 DIP `Outline`）、左右各 52 DIP
留白、24 DIP `StandardIcon::Search`/`Close` 图标、40 DIP 清除圆钮，容器与清除按钮各用一份
`InteractionFeedback`（悬停 8%、焦点 12%、水波纹、3.5 DIP 焦点环）；标准图标新增
`StandardIcon::Search`（`kStandardIconCount` 变为 11）。测试 `tests/unit/ui/search_box_tests.cpp`
（组 `[searchbox]`），`control_gallery --searchbox` 增加手动核对页。

**NavigationView**：新增 `NavigationView`（`include/jewel/ui/controls/navigation_view.hpp` /
`src/ui/controls/navigation_view.cpp`），把 SplitView、SearchBox 与列表能力组合成自适应
应用外壳：`Auto`/`Left`/`LeftCompact`/`LeftMinimal` 四种显示方式（Auto 按 ≥1000 / ≥640
宽度解析并自动同步开合），面板开合 `AnimatedValue` 动画与 `Auto` 切换，`LeftMinimal`
浮层 `Scrim`、点击遮罩与 `Esc` 收起、面板完全收起时清焦点；元素槽 `paneHeader`/`paneFooter`/
`header`/`content` 经 `PageHost` 挂载并保活；展开面板可选内嵌 `SearchBox`（文本/提交回调
转发）。导航条目是 `ListItem` 原子控件（`items`/`footerItems` 经 `ItemsProperty`/`FooterItemsProperty`
随元素快照往返），统一下标 `selectedIndex` + `onSelectionChanged`/`onItemInvoked`，方向键
漫游并确保可视，`ListItemVisual` 新增 `"navigation"`/`"navigation-compact"` 变体（Full 药丸
选中指示器、窄栏 40×32 指示器、`InteractionFeedback` 状态层）；`NavigationViewVisual`
（MD3 `navigation_view_visual.cpp`）绘制 `Surface` 底、`SurfaceContainerLow` 面板 + 1 DIP
`OutlineVariant`、浮层 level1 阴影与 32% `Scrim`。标准图标新增 `Menu`/`Home`/`Folder`/
`Settings`（`kStandardIconCount` 变为 15）。测试 `tests/unit/ui/navigation_view_tests.cpp`
（组 `[navigationview]`），`control_gallery --navigationview` 增加手动核对页。

**Expander**：新增 `Expander`（`include/jewel/ui/controls/expander.hpp` /
`src/ui/controls/expander.cpp`）：标题栏 + 可折叠内容区，内容经 `PageHost` 槽挂载并保活，
收起只折叠宿主并清理其中焦点；`header()`/`content()`/`isExpanded()`/`expandDirection()`
对应 `HeaderProperty`/`ContentProperty`/`IsExpandedProperty`/`ExpandDirectionProperty`，`Down`/`Up` 两种展开方向，
`onExpandedChanged` 只在用户点击标题栏、空格/回车或 `toggle()` 时调用，程序化写入不回调，
回调经 `ExpanderPayload` 穿过 `Element` 快照。展开进度由 `AnimatedValue<float>` 驱动
（打开 `StandardDecelerate`、收起 `StandardAccelerate`，无时钟直接落到终值），高度、裁剪
与箭头旋转连续过渡；标题点击只在标题区域按下并松开时切换，内容区子控件保持自己的输入
语义，禁用时吞掉输入并清焦点。契约追加 `ExpanderView`/`ExpanderVisual`/
`createExpanderVisual()`，MD3 实现 `expander_visual.cpp`：`SurfaceContainerLow` 容器、
1 DIP `OutlineVariant` 边框、`Medium` 圆角、`TitleMedium` 单行标题、24 DIP 随进度旋转的
chevron、展开分隔线，以及 `InteractionFeedback` 状态层/水波纹/3.5 DIP 焦点环和禁用配色。
测试 `tests/unit/ui/expander_tests.cpp`（组 `[expander]`），`control_gallery` 增加 `Expander`
核对页。

**TreeView**：新增 `TreeViewItem` 与 `TreeView`（`include/jewel/ui/controls/tree_view.hpp` /
`src/ui/controls/tree_view.cpp`）：条目持有标题、可选辅助文本、尾部文本、`SvgDocument` 图标与
子条目列表，展开/收起只折叠子树宿主并清除其中焦点、不卸载子条目；展开进度由
`AnimatedValue<float>` 驱动（打开 `StandardDecelerate`、收起 `StandardAccelerate`，无时钟直接
落终值），条目高度按 `行高 + reveal × 子树高` 连续变化并裁剪。`TreeView` 管理根条目、选中
集合（`SelectionMode` 从 `list.hpp` 抽到 `selection_mode.hpp` 共用，`None`/`Single`/`Multiple`）
与键盘漫游：`↑`/`↓`/`Home`/`End` 移动焦点并跳过折叠子树与禁用项，`→` 展开或进入首个子
条目，`←` 收起或回到父条目，空格/回车选中并激活；点击标题行选中激活，点击箭头只切换展开
且按下/抬起不在同一区域时不触发。程序化写入选中与展开均不回调；`onSelectionChanged` /
`onItemInvoked` 随 `TreeViewPayload`、条目 `onExpandedChanged` 随 `TreeViewItemPayload` 穿过
`Element` 快照。契约追加 `TreeViewItemView`/`TreeViewItemVisual`/`createTreeViewItemVisual()`，
MD3 实现 `tree_view_item_visual.cpp`：56/72 DIP 行高、每级 24 DIP 缩进、24 DIP 箭头槽/图标、
`BodyLarge` 标题、`SecondaryContainer` 全圆角选中药丸、随 reveal 旋转的 2 DIP 折线箭头，以及
`InteractionFeedback` 状态层/水波纹与 38% 禁用内容。测试 `tests/unit/ui/tree_view_tests.cpp`
（组 `[treeview]`），`control_gallery` 增加 `TreeView` 核对页。


**内置控件不再有中央注册表（裁剪）**：原来的 `kBuiltins` 把 18 个控件全部引用一遍，等于让
它们永远是链接期可达的——只用 `TextBlock` 的 app 也会链上整套控件与它们的视觉实现，
`/OPT:REF` 与 LTO 无从下手。现在控件在自己类体里写一行 `JEWEL_INSTANCE_FACTORY(自己)`
（`include/jewel/ui/widget.hpp` 的宏），元素快照时把这个工厂带上，协调器优先用它、没有才查
`WidgetFactoryRegistry`（留给需要构造参数或测试替身）。工厂带着它造的类型，快照时与元素类型
比对——子类会继承基类的 override，造出来的是基类，这种工厂必须丢弃，否则会静默挂上错误类型。
`src/ui/controls/builtin_factories.cpp` 因此删除。

**目标**：把"怎么画、怎么动"从 `jewel_ui` 的控件里搬到设计包里，并且做到**一条 configure
命令**换掉整套外观与外观行为：

```powershell
cmake --preset windows-msvc-release -DJEWEL_DESIGN=everyday
```

**为什么不做成"效果表"**：一开始的方案是把外观拆成"效果种类 + 参数表"（内外焦点环、蒙版
或水波纹……），由框架穷举。这条路走不通——它把"外观有哪些"固化进了框架，第三方包既不能
加第三种焦点环，也不能重排绘制顺序。正确的形状是**包提供实现类**：控件只转发状态，包实现
`measure`/`surface`/`stateChanged`/`paint`（按钮另有 `pressed`/`released`，文本框另有
`contentBox`），想画什么都行。

**新增/修改文件**

- `include/jewel/style/control_visual.hpp`：`VisualHost`、五组 `*View`/`*Visual` 与五个工厂
  函数。
- `src/style/md3/visuals/{button,toggle_switch,text_box,text_block,scroll_viewer}_visual.cpp`：
  MD3 的全部绘制与动画。
- `src/ui/controls/*.cpp`：只剩语义与布局。`button.cpp` 469 → 203 行，`toggle_switch.cpp`
  376 → 172 行，`text_box.cpp` 1202 → 1019 行，`text_block.cpp` 236 → 222 行，
  `scroll_viewer.cpp` 333 → 301 行（布局缓存、编辑、撤销、滚动几何都留在控件，绘制搬走）。
- 变体**不再是框架枚举**：`Button::Variant` 与 `TextFieldVariant` 删除，改为设置样式名
  `variant("outlined")`。框架不认识任何名字，包自己解释；空字符串与不认识的名字落到包的
  默认样式。`ButtonView`/`TextBoxView` 里的 `int emphasis` 随之换成 `std::string_view variant`。
- `include/jewel/ui/control.hpp`：`Control` 自己实现 `style::VisualHost`，九个转发只写一遍。
- `src/style/md3/visuals/focus_ring.{hpp,cpp}`：MD3 焦点环的画法只在包里，`include/` 下
  不再出现任何 `md3` 前缀的绘制函数。

**链接图（必须无环）**

```text
jewel_paint ────┬──────────────┐
                │              │
jewel_style_md3 │              │      （token 表，不依赖 style_api）
      ↑         │              │
jewel_style_api ┴──────────────┤
      ↑                        │
jewel_style_md3_visuals ───────┘      （依赖 style_api + paint）
      ↑
jewel_ui                              （PRIVATE 链接选中的视觉实现）
```

包实现永远不依赖 `jewel_ui`；反过来 `VisualHost` 用虚接口把控件能力（动画、锚定变量、
外观覆盖合并）回给实现，所以实现既能自己拥有动画，又不会与 `Control` 的合并规则出现两套
真相。

**验收**：ui 232 用例 / 1847 断言、golden 83 / 1041、style 20 / 576、perf 23 / 841 全绿，
且黄金帧与迁移前逐像素一致（迁移只搬代码，不改外观）。

**下一步**：`Card`、`ToggleButton`、`Chip` 已按这条形状落地，后续新控件同样直接写视觉实现，不再往
`jewel_ui` 里写绘制代码；`Border`、`Image`、`VectorImage` 也按同一形状迁移它们的画法。
`Window` 仍取 `ColorRole::Surface` 作为客户端底色——那是 token schema 的语义角色，任何包
都必须提供，因此不算主题专属知识。

---

## 阶段 7：窗口、异步布局与多线程（M6）

### S7.1 窗口模式、DWM、边框画刷、背景

**状态：进行中。** 已完成：五种 `WindowMode` 映射、`TitleBarless` 的顶部非客户区归零 +
`WM_NCHITTEST` 顶部缩放命中、`Window::drag()`（等价 WPF `DragMove()`）、DWM 圆角/背景材质/
边框颜色/深色标题栏与 `capabilities()` 版本探测、样例 `samples/window_modes`、
`tests/unit/ui/window_tests.cpp` 的外观选项与能力一致性用例、**浮层窗口的平台语义**（见下）。
未做：`layered`（透明交换链）、模态 `showDialogAsync`、`effective*` 回退查询、
`tests/manual/window_modes.md`。

**浮层窗口（先做的那一半，2026-12）**：PC 上的菜单/提示条/下拉必须能超出窗口边界，所以
"窗口内 overlay"只能是其中一条腿，底座是真正的多窗口。这一步只做底座，不做控件：

- `WindowDesc` 补 `owner`（原生句柄）、`position`（首次显示的屏幕位置，DIP）、
  `activatesOnShow`；`IWindow` 补 `setPosition()`/`position()`。`owner` 直接交给
  `CreateWindowExW` 的父窗口参数，浮层的层级与"不进任务栏"因此由系统保证。
- 不激活是**三层**：`WS_EX_NOACTIVATE`（点它也不抢焦点）+ `SW_SHOWNOACTIVATE`（出现那一刻
  不抢）+ `WM_MOUSEACTIVATE → MA_NOACTIVATE`（点的时候不抢）。少一层就会"弹个提示条，
  用户的输入框丢光标"。
- `setPosition()` 分两步：先按当前 DPI 换算挪过去，再按落点所在显示器的工作区夹紧。跨显示器
  时 DIP→像素的答案取决于落点，一次换算不可能同时对。
- 账目分家：`primaryWindowCount()` 只数独立窗口，`exitWhenLastWindowClosed` 与活动窗口回退
  都只认它们；`closeOwnedWindows()` 在归属窗口结束时一并关掉浮层（`close()` 与被系统关掉
  两条路径都挂钩）。
- 验收：`tests/unit/platform/window_tests.cpp` 用真窗口断言 `GW_OWNER`、`WS_EX_TOOLWINDOW`/
  `WS_EX_NOACTIVATE`、落点与夹紧、`GetActiveWindow()` 没被抢；`tests/unit/ui/window_tests.cpp`
  用注册表断言计数与级联关闭（无需显示器）。

**`Popup` 与"先量后摆"**：浮层的内容尺寸由内容自己决定，而位置又取决于尺寸，所以窗口必须能
"先建好、量完、再显示"。为此 `Window::prepare()` 把 `show()` 拆成两半（建原生窗口 + 挂内容 +
按内容定尺寸 + 编码首帧 / 让它出现），并加了 `WindowOptions::sizeToContent`、
`Window::position()`（读写客户区左上角的屏幕位置，越界夹紧）与 `Window::workArea()`。
摆放算法 `placePopup()` 是纯几何：首选方向装不下就翻到对面、最后夹进工作区，因此能被无窗口
用例直接覆盖（`A popup flips to whichever side has room`）。锚点靠两个新助手：
`Widget::boundsInRoot()`（累加父链平移，得到客户区坐标）与 `Widget::rootWindow()`。
`Popup` 自己不是控件：它持有一个浮层窗口，反复打开只重摆不重建。

**浮层的圆角与投影交给 DWM**：第一版给浮层加的是窗口类的 `CS_DROPSHADOW`，结果是窗口矩形
外面一圈硬阴影——它不跟着圆角走，看起来像贴在内容外面的框。正确做法是让浮层**有 frame**：
`WS_POPUP | WS_THICKFRAME`（`resizable` 不会摘掉这一位），客户区用 `WM_NCCALCSIZE` 铺满整个
窗口矩形，于是用户抓不到边框、拖不动尺寸，而 DWM 把它当普通窗口给圆角与柔和投影。顺带两条
经验：

- `WM_NCCALCSIZE` 的两种入参都要处理。只处理 `wParam == TRUE` 时，`wParam == FALSE` 那一趟会
  走默认处理、按 frame 缩进几像素——表现是"设了 420 宽，量出来 418"，内容于是意外换行。
- `sizeToContent` 的尺寸必须向上取到整设备像素：平台按四舍五入换算，418.11 DIP 落成 418，
  一行字就折行了。

**字形图集必须按设备一份（真 bug 记录）**：`SceneComposer` 原先自带 `GlyphCache`，于是每个
窗口各有一套页号（都从 1 开始）和图层号，而设备端只有一套图集纹理、页账本又是按页号全局记账
（`uploadedVersion`）——第二个窗口一出现，两边的页互相覆盖，画面上就是"提示条一弹出来，主窗口
的字就乱"（形状全对，只有字坏）。修法是把 `GlyphCache` 挪到 `RenderService`（一个设备一份），
`SceneComposer` 改成接引用；LRU 帧号也改成由共享缓存自己推进（`tickFrame()`），否则各窗口
各数一份，会把别的窗口正在用的页判成最旧。`GlyphKey` 里已经包含字号（像素量化）、子像素档位
与格式，所以不同 DPI/不同窗口共用一个缓存是安全的。

**逐像素透明浮层**：DWM 只给四档圆角（Default/Square/Round/Small）和它自己的矩形投影，做不到
"阴影附着在任意剪影上"。要完全自绘，浮层就得是分层窗口（`WS_EX_LAYERED`，无 frame）：渲染线程
把场景画进离屏目标、读回内存，再由 `UpdateLayeredWindowIndirect` 交给系统合成。`WindowDesc`
加 `transparent`、`IWindow` 加 `presentBitmap()`，`RenderService` 加
`createLayer/destroyLayer/renderLayer`。经验：

- 管线的混合状态本来就是 `SRC_ALPHA/ONE_MINUS_SRC_ALPHA` + alpha `ONE/ONE_MINUS_SRC_ALPHA`，
  所以**只有把离屏目标清成全零**，读回来的颜色才天然是线性预乘的。用主题表面色当底色、只把
  alpha 清零会得到非预乘像素（RGB 有值、alpha 为 0），系统按预乘合成时把它**加**到底下窗口上：
  提示条外围多出一圈发白的光晕，看着像窗口自带的边框，内容里的阴影也变成亮的。这条规则现在
  只在 `detail::clearColorFor()` 里写一遍。
- 离屏目标带 sRGB 编码，线性预乘写回后是 `sRGB(linear(C) × alpha)`；`UpdateLayeredWindowIndirect`
  的 `AC_SRC_ALPHA` 按 sRGB 字节空间解释预乘色，直接交出会让半透明边缘偏亮、阴影又偏黑（窗口内
  直出看不到的桌面锯齿边与硬阴影）。`renderLayer()` 读回后必须经 `detail::layeredWindowPixel()`
  同时校准颜色与等效 alpha，使 DWM 在纯黑/纯白背景端点上匹配线性合成，然后才换 RGBA→BGRA。
- 普通 HWND 的交换链会忽略 alpha（即使 `VK_COMPOSITE_ALPHA_PRE_MULTIPLIED` 也不会合成），
  逐像素透明必须走分层窗口或 DComp。
- 透明窗口没有交换链，`present()` 的守卫必须同时接受"有 surface"和"有 layer"两种窗口。
- `renderLayer()` 的读回缓冲要用离屏目标的实际尺寸；用命令里那份（这里恒为 0）会直接报
  "the destination is smaller than the target"。
- 内容四周为阴影留的空白要**自己报给浮层**（`Widget::visualInset()`）：窗口尺寸包含它，摆放
  则要扣掉它，否则提示条会离锚点整整多出一圈留白。

**第一个浮层消费者是提示条**：`Widget::tooltip()` 存一个字符串，`InputRouter` 在指针进入/离开
时通知窗口，窗口起 600 ms 计时器（移动/按下/滚轮/按键/失焦取消），到点才 `Popup` 一个
`Element(Tooltip(text))`。`Tooltip` 控件只有一个 `TextProperty`，容器/阴影/字色全在设计包：
`TooltipView`/`TooltipVisual`/`createTooltipVisual()` 提供 `shadowBleed()` + `measure()` +
`paint()`，MD3 取 `corner-extra-small`、`InverseSurface`、`InverseOnSurface`、
`ElevationLevel::Level2`、12×6 内边距 + 16 DIP 阴影留白（后来两处浮层都换成了包里那套两层柔和阴影 + 38 DIP 留白，见下）。提示条因此必须走透明路——DWM 的圆角
档位给不出 extra-small，投影也不跟着圆角走。`TooltipVisual::measure` 在可用宽度是无穷时给 `TextLayout` 传 0（= 不限宽）：那是两趟
测量的第一趟，问的是"自然要多宽"；第二趟带着真实行宽进来才折行。把 `infinity` 直接传下去
会把期望尺寸污染成无穷。折行宽度取"一句话"——MD3 包按 **60 个汉字**（`60 × body-small 的
字号`，12 号就是 720 DIP）算，而不是写死像素；但**先问自然宽度、超了才按上限重排**，直接拿
上限去排会把短句也撑到上限那么宽（排版把给定宽度当布局宽度回报）。窗口再按落点工作区夹
一次，所以贴近屏幕边缘时会更窄。
`control_gallery --tooltip` 启动即在固定锚点弹一条，便于确定性核对。

**留白与摆放（同一份数字的两个用处）**：提示条的阴影画在卡片外面，而窗口只有"内容要多
大"这一条尺寸通道，于是 `shadowBleed()`（16 DIP）被算进 `measure()`。它同时必须报给浮层：
`Widget::visualInset()` 让 `Popup` 知道"可见本体比窗口小一圈"，`placePopupWindow()` 按本体
算方向与夹紧、再把落点收回来。少了这一半，卡片会离锚点整整多出一个留白（16 DIP），看起来
就是"明明贴着控件，却隔了一段莫名其妙的空白"。测试按"画出来的卡片矩形 == 期望尺寸去掉
留白"对，两处一旦跑偏就会红。

**菜单（`Menu`）与"把浮层挂到控件上"（2026-12）**：提示条验完透明路之后，`Menu` 补上了
`Popup` 缺的那半套**键盘语义**，再往上一层才让控件真正能"点一下弹菜单"。

- `Menu`（`include/jewel/ui/controls/menu.hpp` + `src/style/md3/visuals/menu_visual.cpp`）持有
  `MenuEntry{label, shortcut, enabled, mark, separator}` 与一个高亮行下标；上下移动跳过分隔线
  与禁用行、到头回绕，`Home`/`End` 到首尾可用行，`Enter`/`Space` 激活，`Esc` 交回宿主；打字
  走 `onTextInput` 拼前缀跳转（不是按键）。行高与内边距只在 `MenuVisual` 里有一份，
  `entryAt()` 与 `paint()` 共用；菜单比可用高度高时按 `scrollOffset` 滚动并裁剪，首行/末行
  连容器内边距一起贴边。
- MD3 度量：容器上下 8 / 左右 8、行内 12（文字距容器边 20）、行高 48、宽 112..280、
  `surface-container` + `corner-extra-small` + 与提示条同一套两层柔和阴影；分隔线**贯穿整个容器**（与通栏
  `Divider` 同一条规则）；`MenuEntry::mark` 的对勾与单选点都用路径画，不用字符。
- `Popup` 补三件事：`activates()`（抢焦点，同时意味着失焦即消失——只给"自己管键盘"的浮层
  用；挂在控件上的菜单不抢，见下文"菜单不抢激活"）、`WindowOptions::dismissOnEscape`（Esc 先于
  内容收起浮层）、拿到焦点的浮层把初始焦点交给内容根（`detail::contentRoot()`）；再加一条
  `content(Ref<Widget>)` 通道，回调与状态不必塞进元素快照。
- **挂到控件上**：`Widget::flyout(Ref<Widget>)` / `Widget::contextMenu(Ref<Widget>)` 是**属性**
  （`Widget.Flyout` / `Widget.ContextMenu`，值就是控件），因此能穿过 `Element` 快照重建。
  三条默认手势固定：激活（左键、`Space`、`Enter` 都经 `Button::performClick()` →
  `Widget::onActivated()`）开 `flyout()`；右键按命中点沿父链找 `contextMenu()`、锚点是指针；
  `Shift+F10`/菜单键在焦点控件上开上下文菜单、锚点回落到控件左下角。另留
  `Widget::showFlyout()/showContextMenu()/hideFlyout()` 给自定义手势。
- **开关语义的坑**：菜单开着的时候再点宿主，按下那一下先收起菜单（`dismissAttachedByPointer`）、
  控件随后才被激活，不认这一下就会"刚关掉又打开"，表现成点两次菜单一直开着。窗口因此在浮层
  收起的那一刻打时间戳（`kMenuDismissGrace` = 300 ms，宿主留着不重置），落在窗口里的宿主激活
  只算收起。`Window` 只留一份菜单浮层（`menuPopup_`），宿主是 `WeakRef<Widget>`——菜单开着时
  控件树可能整棵重建。
- **选完即收**：`Menu::activate()`/`Esc` 后 `closeOverlay()` 检查宿主窗口是不是浮层
  （`Window::isOverlay()`，即 `owner` 非空），是就连窗口一起收；同一份菜单当常驻菜单时不会
  自己跑掉。顺带修掉一个 Tab 链缺陷：`Window` 宿主构造里 `focusable(false)`，否则第一下 Tab
  落在看不见的根控件上，`Shift+F10` 找不到任何控件。
- 确定性核对：`control_gallery --menu`（固定锚点的键盘菜单）与 `--attach`（整个客户区就是一个
  挂了点击浮层 + 右键菜单的按钮）；左键开、再点收、右键开、`Esc` 收、`Tab` + 菜单键开、
  `Enter` 选完自动收、点别处收，七条都按窗口可见性与日志逐条对过。

**子菜单（2026-12）**：`MenuEntry::submenu` 是另一个 `Menu`（控件句柄），展开时在**菜单自己的
窗口**上再开一层浮层，于是菜单可以一级一级挂下去。

- `Window::showSubmenu()` 与 `Widget::flyout()` 是同一套浮层（同一个 `menuPopup_`、同样不抢激活
  与透明），区别只在锚点：子菜单的锚点是**一行**、摆在行右侧，`MenuVisual::submenuAnchor()`
  由设计包给出它的右边缘（MD3 推到卡片边而不是行边，否则子菜单会压进卡片里）。
- **整条链一起收**：两级浮层都不抢激活（见下"菜单不抢激活"），"父菜单因失焦而消失"根本不会
  发生；反过来宿主要在自己失焦时收起整条链（`hideAttached()`），子菜单由父窗口的 `impl_->hide()`
  先收。`Window::Impl::show()` 仍先置 `visible_` 再 `native_->show()`，因为显示时同步派发的消息
  处理必须看到"已经开着"的状态。
- `Window::Impl::hide()` 先收自己的子菜单，所以收起根浮层等于收起整条链；选中叶子项时
  `Menu::activate()` 会沿归属链走到最外层再收，子菜单的上级不会留一片在屏幕上。
- 键盘：`Right`/`Enter`/`Space` 在有下一级的行上只展开（不触发激活回调），`Left` 回到上级；
  指针悬停到带箭头的行展开、移到别的行收起。行尾箭头是描边路径，并占一条槽让快捷键对齐。

**行首图标槽（2026-12）**：`MenuEntry::icon` 是一份 `SvgDocument`，与 `mark` 共用行首那一条槽。

- 槽宽按"整列里有图标"来算（24 DIP），图标画成 20 DIP 居中；有标记的行画标记、否则画图标
  ——状态优先于装饰，一行也只画得下一样。整列因此仍然左对齐，文字比纯标记菜单右移 8 DIP。
- 图标画的是路径（`SvgDocument::toShapes()` + `placement()`），`currentColor` 由包按行的文字色
  解析：换主题自动跟着变，禁用行按整体不透明度压到 38%，多色图标也一起变淡。不进图集、不需要
  位图资源，也没有字符图标那种"随字体变形"的问题。
- 绘制列表是缓存的，`toShapes()` 只在菜单重画时跑一次；一行一个图标，菜单行数本来就是个位数。

**下拉选择框 `ComboBox`（2026-12）**：设计 05 §7.1 的"选择"一类里最常用的一个（MD3 的 Exposed
dropdown menu）。展开的菜单就是 `Menu`，摆在窗口的菜单浮层里，因此非激活、键盘转交、点外面与
`Esc` 收起这些弹出语义一行都不用重写。

- 控件（`include/jewel/ui/controls/combo_box.hpp`）：`items()` / `selectedIndex()`（夹到
  `[-1, 选项数 - 1]`，`-1` 清掉选中、显示占位文本）/ `placeholder()` / `variant()` / `selectedText()`，四个
  属性键（`ItemsProperty`、`SelectedIndexProperty`、`PlaceholderProperty`、`VariantProperty`，前三个触发重测，样式名只重绘）。
  `onSelectionChanged()` 与声明式 `OnCommand << action` 只在**用户操作**换项时触发（点菜单行、上下键、
  `Home`/`End`）；用户换项走属性通道（`selectedIndex(index)`），双向绑定因此收得到写回。
- 菜单在 `flyoutForOpening()` 里现配：每行一个选项、选中项带 `MenuMark::Radio`，`minWidth` 设成
  "字段宽 + 两侧阴影留白"让卡片与字段等宽；命令拿控件的弱引用（浮层可能比控件活得久）。菜单
  **不进** `flyout()` 属性——那个属性随元素快照走，会把指向本控件的命令复制到别的实例上。
- 展开态：`Widget::flyoutForOpening()`（虚函数，基类返回 `flyout()`）与 `Widget::onFlyoutChanged(bool)`
  是这次给 `Widget` 补的两个口子，和 `contextMenuForOpening()` 同一个套路。窗口在浮层开合时通知宿主
  （包括浮层窗口自己收起：`Window::Impl::hide()` 通过归属窗口回调 `overlayHidden()`），选择框据此
  把 `open` 交给外观。`Window::Impl::presentFlyout` 改走 `flyoutForOpening()`。
- MD3 外观（`src/style/md3/visuals/combo_box_visual.cpp`）：与文本框同一套字段外壳（同样的内边距、
  40 DIP 最小高度、填充式只圆上角；`"filled"` / `"outlined"`），右侧 24 DIP 的箭头槽里画实心三角，
  按展开进度绕中心翻半圈（`StandardDecelerate` / `StandardAccelerate`）。悬停 8% 状态层、聚焦指示条/轮廓
  2 DIP `primary`、禁用 4% / 38% 都沿用文本框的取值。
- `Menu::initialHighlight()`：菜单打开（拿到焦点）时先落到指定行；下拉框用它停在当前选中项上。
  `items()` 换行时一并清掉。`onFocusChanged` 仍然每次复位高亮与展开记号。
- 键盘：未展开时 `Enter`/空格/`F4`/`Alt+↓` 展开或收起，`↓`/`↑` 换选中（夹住不回绕），`Home`/`End`
  跳首尾；展开后按键归菜单。焦点按输入型控件处理（`focusOnPress`）：点一下就拿到焦点，选完一项
  键盘还在它身上。
- 演示与验证：画廊页加了一行"下拉选择框 + 右侧标签（双向绑定写回）"；`control_gallery --combobox`
  只放一个选择框，选中项一变写日志 `combobox selection: N`。单测组 `[combobox]`（10 例）：选中
  夹取与清空、菜单标记与打开时高亮、点菜单行/键盘换项与回调、按下/取消/焦点状态组、空/禁用不弹、
  控件销毁后残留命令是空操作、声明式命令、双向绑定写回先于命令、尺寸不变时换文字也要重画、MD3
  字段与箭头翻转（场景几何）。
- 真机核验时补上的三处：换项经 `setProperty(SelectedIndexProperty, …)` 写入（直接写成员绕过了观察者，
  双向绑定收不到写回、命令里读到旧下标）；换文字时同时 `invalidatePaint()`（录制的显示列表按
  `paintVersion_` / 尺寸缓存，尺寸被拉满时只标测量会继续画旧字形——键盘换项不重绘）；窗口在
  `focusMenuContent()` 之后再 `present()` 一次浮层（焦点落到菜单才改写"当前行"，首帧在焦点之前
  已经呈出去，打开时的初始高亮此前要等第一次按键才出现，菜单与子菜单同样受益）。

**松手在窗口外也能结束按下（2026-12）**：Win32 窗口从来不做 `SetCapture`，鼠标按着拖出窗口、在外面松开时，
`WM_LBUTTONUP` 送不到窗口，路由器的指针捕获也没人释放——按钮（以及其它靠"按下 / 抬起"切换状态的控件）
就一直停在按下态。这次补上平台层的系统鼠标捕获与"取消"：

- `Win32Window`：任意指针键按下时 `SetCapture`（并记下还按着的键），最后一个键松开后 `ReleaseCapture`；
  捕获期间 `WM_MOUSEMOVE`/`WM_*BUTTONUP` 带着客户区外的坐标照常送到窗口，UI 层按越界坐标算出"松手不在
  按钮上"：不点击，状态回到普通态。松手后清掉 `trackingMouse_`，下一次进窗重新装 `TrackMouseEvent`。
- `WM_CAPTURECHANGED`：捕获被系统收走（窗口失活、别的窗口拿去、开始拖动标题栏）之后不会再有抬起——窗口
  发一条 `PointerAction::Cancel`，让输入层按取消结束这次按下。
- 词汇表 `PointerAction::Cancel` + `InputRouter::pointerCancel()`：沿捕获链派发 `Cancel`（控件把按下态收
  回去、不算点击），释放捕获、清掉悬停。`Escape`、窗口失活（`reset()`）、右键菜单抢占本次按下（打开菜单
  的同时取消这次按下）也统一走取消；`capture()` 换掉一份没等到抬起的旧捕获时同样先取消旧的。
- 控件：`Button`/`CheckBox`/`RadioButton`/`ToggleSwitch` 的 `Cancel` 回到悬停或普通态（`Button` 同时
  `visualReleased()`）；`SegmentedButton`/`Slider`/`ScrollBar`/`TextBox` 一并结束拖动（选区拖动、滑块拖动、
  滚动条拖动）。`Menu` 忽略 `Cancel`。
- 单测：`[input]` 的 `pointerCancel` 派发 `Cancel`、释放捕获、清悬停，`Escape` 取消这次按下；`[controls]`
  的按钮按下后取消回到普通态且不触发点击。

**文本框的默认右键菜单（2026-12）**：补上设计 05 §9.4.1 里"未做"的那一项——`Menu` 现在已经在了。

- `Widget::contextMenuForOpening()`（虚函数，基类返回 `contextMenu()` 属性）：窗口在右键、`Shift+F10`
  与 `showContextMenu()` 时沿父链问每一层"此刻要开什么菜单"，第一个返回非空的即宿主。菜单内容取决于
  当前状态的控件重写它，先按状态准备再返回；返回空表示此刻没有菜单，窗口继续问父控件。
- 为什么不放进 `contextMenu` 属性：那个属性会随 `Element(Widget)` 快照一起走（`collectProperties`
  里有 `ContextMenuProperty`），而"按状态现做的菜单"的命令带着本控件的弱引用——快照一轮，另一个实例就拿到了
  一份命令指向已销毁控件的菜单。默认菜单因此由 `TextBox` 自己持有（`defaultMenu_`，第一次要打开时才建，
  `TextBox()` 保持 `noexcept`）；用户用 `contextMenu(自己的菜单)` 声明时以用户的为准，`contextMenu(nullptr)`
  之后回到默认菜单；禁用的输入框返回空。
- 默认菜单的行按当下状态重建：`撤销 Ctrl+Z` / `重做 Ctrl+Y`（看撤销、重做栈）· `剪切 Ctrl+X` / `复制 Ctrl+C`
  （看有没有选区）· `粘贴 Ctrl+V`（看剪贴板有没有文字）· `全选 Ctrl+A`（已经全选时变灰）；命令走与快捷键
  相同的 `undo()/redo()/cutSelection()/copySelection()/paste()/selectAll()`，拿 `weakSelf()` 弱引用。
- `Window::Impl::presentContextMenu` 改成接收已解析好的菜单（`Window::showContextMenu` 与 `Shift+F10` 的
  父链遍历各自调 `contextMenuForOpening()`）；右键的 `openAttached` 遍历同样改成逐层问。
- 单测（`[textbox]`）按状态逐项核对可用性、走菜单命令做复制/剪切/粘贴/撤销/重做并检查回调后的可用项、
  剪贴板为空与禁用态、用户菜单接管与摘掉后回默认、输入框销毁后残留命令是空操作。

**菜单项动作与画廊菜单（2026-12）**：菜单不再是"纯外观"——每一行能做什么写在行上。

- `MenuEntry::command`（`Command`，与按钮的声明式回调同一个类型）：叶子行激活时
  `Menu::activate()` 先调用它、再上报 `Menu::onActivate(index)`；有下一级的行只展开、不调用；
  分隔线、分组标题与禁用行本来就不会被激活。`onActivate` 因此只留给"所有行都适用"的收尾。
- 命令里常要改写菜单项（勾选/单选标记跟着状态走），`activate()` 先把命令拷出来再调用、
  之后不再碰那一行——`items()` 换掉之后旧引用就悬空了。
- `MenuEntry` 的相等比较改成手写的逐字段（`command` 不参与：`std::function` 没有相等语义）。
- 画廊页的视图菜单改由 `State` 声明：`viewMode`（列表/网格，子菜单里单选）、`compact`、
  `showSidebar`、`showRuler`（开关）、`menuAction`（最近一次动作），菜单行由
  `gallery::viewMenuEntries()` / `viewSubmenuEntries()` 生成、命令写状态并请宿主
  `refreshViewMenu()` + `setState()`；页面加了一行状态（`视图：… · 侧栏 … · 标尺 … · 菜单操作：…`），
  选一项菜单，页面与下一次打开的菜单标记同时变。图标辅助函数也从 `main.cpp` 挪进
  `gallery_page.hpp`（`gallery::listIcon()/infoIcon()`），两个文件共用一份。
- 单测覆盖命令与下标回调的先后、禁用行/标题/子菜单行不跑命令、命令里改写菜单项后照常
  收尾、以及改写后的新行照样能激活。

**菜单分组标题（2026-12）**：`MenuEntry::heading` 把一行声明成一段的标题。

- 标题只有一行字：MD3 `label-medium`（12/16、Medium）+ `on-surface-variant`，行高 32 DIP
  （上下各 8 DIP），左边与行首的图标/标记对齐（不占行首/行尾槽，也不进"最宽的一行"的
  行首槽计算）。MD3 的菜单 token 里没有标题这一档，字阶与颜色取自同一套令牌，理由与
  `Divider` 一致：标题是说明，不是可点的项。
- 不可高亮、不可激活：`entryAt()` 命中标题时返回 `kNoEntry`；键盘漫游、`Home`/`End`、打字
  跳转与 `activate()`/`expand()` 统一按"不是分隔线、不是标题、且可用"过滤（`menu.cpp` 里
  的 `selectable()`），所以高亮永远停不在标题上，`Enter` 也不会把标题当成一次选择。
- `hasMarks`/`hasIcons`/`hasSubmenus` 也把标题排除在外：标题不参与"整列要不要留槽"的判断。
- 演示：`control_gallery --menu` 以"编辑"标题开头，`--attach` 的菜单以"视图"标题开头（标题
  之下第一行"布局"带下一级），画廊页的视图菜单分成"布局/其他"两段。单测覆盖高度、键盘
  跳过标题、打字跳转不落标题、点标题无反应与点标题之下的行照常激活。

**浮层的锚点与阴影（2026-12）**：两处手感问题，一起改掉。
- 下拉菜单的锚点从控件**右下角**改成**左下角**：菜单与触发器左对齐、贴在它下面。锚在右下角
  会把整块菜单推到触发器右边，看起来像开在了别处。指针右键仍然锚在指针位置，键盘"右键"
  回落到控件左下角。
- 阴影原来直接用 MD3 的 `ElevationLevel::Level3`（模糊 6 DIP、下移 3 DIP、19%）：那是移动端
  尺码，在 PC 的浅色页面上又小又硬。现在 `src/style/md3/visuals/popup_shadow.*` 给菜单、子
  菜单与提示条共用两层 SDF 阴影——接触层（模糊 6 / 下移 2 / 10%）压住卡片边，环境层（模糊
  28 / 下移 10 / 15%）把边界化开。留白跟着从 16 DIP 提到 38 DIP（= 最大那层的模糊 + 偏移），
  否则最外围的阴影会被窗口边缘切出一条直线。

**菜单不抢激活（2026-12）**：挂在控件上的菜单/子菜单改成**非激活浮层**。

- 菜单浮层不再 `Popup::activates()`：`WS_EX_NOACTIVATE` + `SW_SHOWNOACTIVATE` + `MA_NOACTIVATE`，
  宿主窗口的标题栏不变灰，用户手里的焦点（按钮焦点环、输入框光标）原样留着。改成非激活之后
  "父菜单因失焦而消失"这一整类问题都不存在了，`onFocusEvent` 里那个 `toSubmenu` 守卫随之删掉。
- 键盘留在宿主：菜单开着时宿主的 `Events::onKeyEvent`/`onTextEvent` 把按键与文本转给链上最里面
  那一层（`Window::Impl::deepestMenuWindow()` 沿 `menuPopup_` 往下钻），底下的控件树这一段时间
  收不到键盘——与系统菜单一致。`Esc`/方向键/`Enter`/左右/首字跳行都由被转交的那一层处理。
- 指针：在宿主上按下就整条链收起（`dismissAttachedByPointer()`，宿主与时刻留着给 `kMenuDismissGrace`
  认出"这一下是关菜单的"），这一下仍照常交给控件树；菜单浮层上的点击走浮层自己的路由。宿主失焦
  （切到别的应用）时 `hideAttached()` 收链。菜单开着时不弹提示条（`hoverChanged` 里挡掉）。
- **不抢激活顺带暴露的两件事**：
  - 在菜单行上按下 → 浮层立刻收起，鼠标松开落到浮层下面盖着的宿主控件上，于是"点菜单"顺带把
    底下的按钮按响了。根因在路由器：`pointerUp` 在没有捕获时会按落点重新命中测试。现在**没有
    捕获就不派发抬起**（只更新悬停）——按下时接住指针的控件才收得到松开；按在空白处拖到按钮上
    松开、按住的控件中途被重建销毁，这两类误触同样不会再发生。
  - 同一份菜单再打开时内容根还拿着上一次的焦点，`focus()` 什么都不做、`onFocusChanged` 不再
    派发（上一轮的展开记号、首行高亮都留着）。`focusMenuContent()` 因此先 `clear()` 再 `focus()`，
    每次打开都重新派发 `onFocusChanged`，菜单回到同一初始状态。另外 `Window::isSubmenuOpen()`
    让"上一级还在、下一级已被 `Esc` 关掉"能被悬停重新展开（悬停只在换行或下一级确实关着时动手）。
- 验证：`--attach` 真鼠标/真键盘（`SendInput`）跑通——菜单开着时 `GetForegroundWindow()` 一直是
  宿主；`WS_EX_NOACTIVATE` 在浮层窗口上；左键开/再点收/右键开/`Down+Enter`/`Right` 展开子菜单/
  `Esc` 逐级回退/`Esc` 收根/悬停重开/悬停换行收起/首字跳行/点菜单行选中且不误触下面按钮。

**滚动与虚拟化的两处回归（2026-12）**：都是"坐标系/生命周期没对齐"，与手感无关。

- **重建把虚拟化的行清空了**：页面重建（点一下开关、选中一行）会重新声明整棵树，而虚拟化
  的行不在元素里——协调器把它们当成多余子节点清掉。面板当时只比首末下标，认为窗口没变就
  什么都不做，列表于是空白，直到下一次滚动才恢复。现在虚拟行归面板管理，外部协调不再卸载行；
  重建时重新绑定行内容，保留可复用的实例和行高缓存。
- **焦点一进文本框页面就往顶部跳**：`ScrollViewer::bringIntoView()` 沿父链累加
  `layoutBounds()` 得到的是**视口坐标**（正文容器把内容整体平移了 `-offset`），和滚动偏移
  一比就错。改成取"目标与正文容器的 `boundsInRoot()` 之差"——两份平移相减抵消，得到的才是
  内容坐标；顺带不怕"这一帧的排布还没跟上滚动"。

**对话框 `Dialog` 与模态窗口 `showDialogAsync`（2026-12）**：设计 05 §7.1 的 `ContentDialog` 与 §12.1 的
模态窗口两件事一起落地，分成两条腿：

- 窗口内 overlay：`Dialog`（`include/jewel/ui/controls/dialog.hpp`）铺满窗口的遮罩 + 居中卡片，标题 / 正文 /
  动作（`DialogAction{label, result, enabled}`，`DialogResult` 见 `dialog_action.hpp`）都走属性键
  （`TitleProperty`/`MessageProperty`/`ActionsProperty`，触发重测）；`onClosed(DialogResult)` 与 `OnCommand << action` 结束
  时回调一次。MD3 外观（`dialog_visual.cpp`）：`Scrim` 32%、`SurfaceContainerHigh`、`corner-extra-large`
  28、24 内边距、宽 280..560，浮层同套柔和阴影；动作是文本按钮（`LabelLarge`/`Primary`，复用
  `InteractionFeedback`）。`DialogVisual` 另外提供 `cardBounds()` / `actionBounds()` / `actionAt()`，命中与
  绘制同一份几何。`Tab`/`Shift+Tab` 只在可用动作间循环、`Enter`/空格激活、`Esc`/点遮罩以 `Cancel` 结束、
  点正文不关；`Window::presentDialog()` / `closeDialog()` / `isDialogOpen()` / `currentDialog()` 把它挂成
  窗口最后一个子控件（铺满、命中优先）并在关闭后恢复焦点。
- 模态窗口：`Task<DialogOutcome> Window::showDialogAsync(const Window* owner = nullptr)`（`DialogOutcome`
  含 `result` 与可选的 `data`）：调用者（对话框窗口）照常显示，平台 `IWindow::setEnabled(false)` 禁用
  owner 输入，并把 owner 的句柄作为 `WindowDesc::owner`（拥有窗口，不进任务栏）；返回的
  `Task<DialogOutcome>` 挂在 `Window::Impl` 的 `DialogSignal` 上，`close(result)` / `Esc` / 标题栏关闭 /
  关闭 owner 都完成它并恢复 owner 启用。`Window::close(DialogResult result = None)` 默认参数兼容旧调用。
- 消息派发的收尾：事件回调里关窗口不能当场销毁还在消息处理栈上的原生窗口。`Window::Impl::close()`
  在派发深度 > 0 时先隐藏、把 `closeNow()` 排到 `detail::postUiTask()`；平台新增
  `IPlatform::setMessageDispatchHook()`，`Application::run` 在每条消息 `DispatchMessage` 返回后调用
  `detail::runDeferredUiTasks()`。`handleCloseRequested()`（`WM_CLOSE`）同样把模态收尾推迟到派发之后。
- 演示与验证：画廊页加"打开对话框"按钮；`--dialog` 核对窗口内对话框（动作 / `Esc` / 遮罩 / `Tab`+`Enter`，
  日志 `dialog demo result: X`），`--modal-dialog` 核对模态窗口（`GetWindow(GW_OWNER)` 是所有者、
  `IsWindowEnabled(owner)` 在开着时为假且点它不触发、关闭后恢复、Tab+Enter→OK、Esc→Cancel、
  `WM_CLOSE`→Cancel）。单测组 `[dialog]`（9 例 / 109 断言），全量 ctest 91/91。

**形状与文字的交错绘制（2026-12）**：渲染快照此前把形状条目 `items` 与字形 `glyphs` 分成两套列表，
压平时先画完所有形状、再画所有文字——窗口内对话框的卡片盖不住下面页面的文字（文字永远在最上层）。
现在场景快照按画笔顺序记下每条字形运行的绘制位置（`SceneSnapshot::glyphPositions`：画在第几个形状
条目之后；UI 侧的片段缓存连同相对位置一起复用，拼接时按当前形状数平移），`finishScene` 压平时把
字形批次插进形状批次之间（必要时把一个形状批次切成两段）；有合成组时字形仍随根收尾绘制（合成组
只覆盖形状条目）。新增渲染单测（`[scenebuilder]`：字形批次按位置与形状批次交错、缓存路径与全量
压平一致）与 UI 片段缓存单测（`[scenecache]`：字形位置随片段复用平移），以及像素级黄金用例
"An in-window dialog covers the page text below it"（`golden.ui`：卡片内与"只有对话框"逐像素一致，
卡片外页面文字仍被遮罩压暗可见）。

**页面与导航控件套件（2026-12）**：新增 `Page`、`Frame`、`TabItem`、`TabControl` 与共享内部件
`PageHost`（`src/ui/page_host.{hpp,cpp}`）。`Page : ContentControl` 是纯页面容器（`TitleProperty`、
继承的背景/内边距/内容，不聚焦、默认透明）；`PageHost` 为每个页面槽持有 `PageSlot`，懒挂载、
切换时折叠保活（`Visibility::Collapsed`）、`updateSlot()` 就地协调、`releaseSlot()` 才卸载，
活动槽切换时清掉旧槽里的焦点。`Frame`（默认模板只有一个 `PART_PageHost`）提供 `navigateTo`/
`goBack`/`goForward`/`clearHistory`/`canGoBack`/`canGoForward`/`backDepth`/`forwardDepth` 与可取消的
`onNavigating` + `onNavigated`；新导航清空前进栈并释放前进页面，历史项保留页面槽以保存页内状态。
模板系统新增 `PART_Items` 部件（`kItemsPart`、`TemplateAccess::itemsHost()`，`Reconciler::childHost()`
优先于 `PART_Content`），`TabControl` 的默认模板是 `Grid` 三行（`Row` 标签条 `PART_Items` + 1 DIP
`Divider` + `PageHost` `PART_PageHost`），元素子节点就是原子控件 `TabItem`（`HeaderProperty` /
`SelectedProperty` / `PageProperty`，携带页面元素但不是页面的视觉父控件，自身不可聚焦时由 TabControl 设
当前标签可聚焦）。`TabControl` 单选（`SelectedIndexProperty`，声明式写入先在挂载前记成待定请求；程序化
不回调，用户切换触发 `onSelectionChanged` / 命令并通知属性绑定）、默认第一个可用标签、禁用跳过与
越界落最近可用项、指针按下只选中不抢焦点（`focusOnPress(false)`）、`Tab` 进入选中标签后
`←/→/↑/↓/Home/End` 在标签间真实转移焦点并切换、`Tab` 从
选中标签进入页面内容、每页首次选中懒挂载后保活、页面元素变化就地协调。新增 `TabItemView` /
`TabItemVisual` / `createTabItemVisual` 契约与 MD3 `tab_item_visual.cpp`（48 高、最小宽 90、LabelLarge、
选中 Primary / 未选中 OnSurfaceVariant / 禁用 38%、顶部圆角状态层与 `InteractionFeedback` 水波纹/
焦点环）；新增 `TabBackgroundView` / `TabBackgroundVisual` / `createTabBackgroundVisual` 契约与
页签区背景层原子控件 `TabBackground`（`PART_TabBackground`，模板第一行 `Stack` 的底层，标签条
`PART_Items` 在上）；控件只把选中标签相对背景层的矩形与是否有选中交给包；指示条是背景层在包里
的内部实现（MD3 在 `tab_background_visual.cpp` 里画 3 DIP 高、底部对齐、`Primary`、圆角 1.5 DIP
的指示条，并在选中矩形变化时于包内按 `EmphasizedDecelerate` 对 x 与宽度做平滑滑动/伸缩，首次
布局直接落位），不需要指示条设计的包 `paint()` 留空即可。
画廊页加三标签演示（`SelectedIndexProperty` 双向绑定 + 当前标签刷新）；单测组 `[page]`（2 例/19 断言）、
`[frame]`（3 例/86 断言）、`[tabcontrol]`（4 例/112 断言）、`[tabitem]`（1 例/7 断言）。

**数字输入框 `NumberBox`（2026-12）**：`NumberBox`（`include/jewel/ui/controls/number_box.hpp`）是只收数字的
单行输入框，文本编辑整份交给内部子 `TextBox`（光标、选区、撤销、剪贴板、输入法、默认右键菜单与
`TextBox` 同一套手感），控件只负责数值：`value()` 在 `minimum()`..`maximum()` 里（范围永不倒挂，
默认 double 最小/最大有限值，初始 0、`step()` 1、`largeStep()` 10）；键入只改草稿，`Enter` / 失焦 /
`commit()` 才用 `std::from_chars` 解析（允许首尾空格、拒绝 `nan`/`inf`/尾部垃圾），合法就夹进范围并
按最短往返格式化回文本，非法退回当前取值；程序化写入不回调，`onValueChanged(double)` 只在用户操作
（步进按钮、键盘步进、提交文本）真的改值后调用一次，`OnCommand << action` 接到它上面。键盘在捕获阶段由
`NumberBox` 拦截 `↑`/`↓`（`step`）、`PageUp`/`PageDown`（`largeStep`）、`Enter`/小键盘 `Enter`（提交）、
`Esc`（丢弃草稿），其余归文本框；焦点落在子文本框（整只控件唯一停靠点）。右侧步进列由设计包画
（新增 `NumberBoxView` / `NumberBoxVisual` / `createNumberBoxVisual` 契约，`number_box_visual.cpp`）：
32 DIP 宽 + 2 DIP 缝、与文本框同高同圆角，filled 用 `SurfaceContainerHighest`、outlined 透明 + 1 DIP
`Outline`，1 DIP `OutlineVariant` 分隔线、2 DIP 圆头折线箭头（`OnSurfaceVariant`，禁用 38%），每半格
各有悬停 8% / 按下 12% 状态层，几何（`trailingInset`/`measure`/`fieldBounds`/`spinAt`）全在包里；按下
与松开落在同一按钮才算一步（跨按钮/缝/`Cancel` 不算），点按钮先让文本框失焦提交草稿再步进。`Control`
新增 protected `onEnabledChanged(bool)` 钩子，`NumberBox` 用它把禁用同步给内部文本框；内部子文本框
是父控件直接管理的 `TextBox`（不作为声明子项），元素快照重建不会把父控件刚转发的值/占位/样式
盖回默认值。画廊页加填充式（双向绑定 + 标签）与描边式两只演示；单测组 `[numberbox]`（6 例 / 193 断言）。

**范围滑杆 `RangeSlider`（2026-12）**：`RangeSlider`（`include/jewel/ui/controls/range_slider.hpp`）
在 `minimum()`..`maximum()` 之间用 `low()` / `high()` 夹出一段区间（始终 `low <= high`，程序化写入
不回调，用户操作最多回调一次 `onValueChanged(low, high)`，`OnCommand << action` 接到它上面）。指针按下
把离指针更近的拇指挪到指针处并 1:1 拖拽（拖拽不推对方；两拇指重合时中心左侧拖下界、右侧拖上界；
松在控件外也算，取消停在原处）；键盘单焦点停靠点 + 活动拇指：方向键/PageUp/PageDown/Home/End 步进
（碰到另一个拇指停下），`Tab`/`Shift+Tab` 在两拇指之间漫游（末端才放行焦点）。新增
`RangeSliderGeometry` / `RangeSliderView` / `RangeSliderVisual` / `createRangeSliderVisual` 契约；
MD3 外观（`range_slider_visual.cpp`）与 `Slider` 同度量与令牌，逐拇指状态层、焦点环跟随活动拇指。
画廊页加范围滑杆演示；单测组 `[rangeslider]`（5 例）。

**文本框默认右键菜单的行首图标（2026-12）**：`TextBox::buildDefaultContextMenu()` 给撤销 / 重做 / 剪切 /
复制 / 粘贴 / 全选六行各配行首图标。图标归设计包：`style::StandardIcon` 与模板
`style::standardIcon<StandardIcon::X>()` 定义在 `include/jewel/style/standard_icons.hpp`；当前由
`src/style/icons/*.cpp`（生成自 `third_party/lucide` 的精选 Lucide 子集）为每枚图标给出独立
24×24、2 DIP 圆头描边的 `currentColor` 路径（`SvgDocument::parse` 首次用到时解析并缓存；未知值
返回空文档，菜单行退回只有文字）。`MenuVisual` 画在行首图标槽里，禁用行随整体不透明度变淡。
[textbox] 与 [icons] 用例核对菜单图标以及全部内置图标都能解析并落在 24×24 视图盒内。

**字形与形状交错后的纹理槽（2026-12）**：`VulkanDevice::recordBatches()` 在布局/描述符集切换的
分支里直接推了遗留的 `push.imageSlot`，而按纹理槽更新的 `else if` 又被这条分支吃掉：字形批次插进
形状批次之后，紧跟文字的 SDF 路径图标（菜单行首图标、无容器的图标按钮）会采样上一张纹理。重绑分支
现在按当前批次重设 `imageSlot`；新增黄金用例 "An SDF icon right after a glyph run samples its own
texture"（无修复时加号缺角被上一张方块纹理涂满）。

**分裂按钮 `SplitButton`（2026-12）**：`SplitButton` 继承 `Button`（文本 / 样式名 / 点击回调 /
`Command` / 属性键全部复用），右侧下拉段展开 `flyout()` 声明的浮层（通常是 `Menu`）。MD3 Expressive
`SplitButtonSmallTokens` 外观（`split_button_visual.cpp`）：高 40、两段之间 2 DIP 缝、主段最小宽 64
（内边距 16/12）、下拉段 48（13 + 22 DIP `arrow_drop_down` 三角 + 13），外角 `corner-full`、内角随
悬停/按下在 `extra-small`↔`medium` 之间形变，菜单展开期间下拉段保持展开态；两段各一份
`InteractionFeedback`，状态层/水波纹按段裁剪，焦点环沿整只控件轮廓。指针按下与松开必须落在同一段
才算数（2 DIP 缝归下拉段、跨段与控件外松开不算、`Cancel` 两段都收回）；`Enter`/`Space` 触发主动作，
`↓`/`Alt+↓`/`F4` 走 `onDropDownActivated()`（默认 `showFlyout()`），`onActivated()` 不再是开浮层的出口。
新增 `SplitButtonView` / `SplitButtonVisual` / `createSplitButtonVisual` 契约；画廊页加四只演示；
单测组 `[splitbutton]`（8 例 / 90 断言）。

**目标**：Normal/TitleBarless/Borderless/Popup/ToolWindow 与 Win11 DWM 能力。

**新增/修改文件**

- `include/jewel/ui/window_mode.hpp`
- `include/jewel/ui/window_backdrop.hpp`
- `include/jewel/ui/window_capabilities.hpp`
- `include/jewel/ui/window.hpp`（扩展）
- `include/jewel/ui/window_options.hpp`（扩展）
- `src/ui/window.cpp`
- `src/platform/win32/win32_window.cpp`（扩展）
- `src/platform/win32/dwm_chrome.cpp`
- `src/platform/win32/win32_capabilities.cpp`
- `tests/unit/window/window_options_tests.cpp`
- `tests/manual/window_modes.md`

**类/函数**

- `WindowMode`、`WindowCornerPreference`、`WindowFeature`、`WindowCapabilities`。
- `Window::mode/layered/backdrop/borderBrush/cornerPreference/capabilities/supports/effective*`。
- DWM：`DWMWA_BORDER_COLOR`、`DWMWA_SYSTEMBACKDROP_TYPE`、corner、dark mode。
- `borderBrush` 仅接受 `SolidBrush`，非纯色拒绝并诊断。
- Win10 回退 `None`；Borderless 可选 `WS_EX_LAYERED`。

**验收**

- 五种模式创建、缩放/拖拽/任务栏/owner 行为正确。
- Win11 边框/背景生效；Win10 no-op/回退。
- 非纯色 borderBrush 不生效且有诊断。

### S7.2 异步布局管线

**目标**：viewport 立即更新，全量布局在 Compute lane 完成。

**新增/修改文件**

- `src/ui/layout_async.cpp`
- `src/ui/layout_scheduler.cpp`
- `src/ui/layout_commit.cpp`
- `src/ui/layout_snapshot.cpp`（扩展结构共享）
- `src/ui/layout_result.cpp`（epoch/提交）
- `src/ui/window.cpp`（`layoutPending`/resize）
- `src/render/scene_builder.cpp`（`resizeTransform`）
- `src/render/vulkan/swapchain.cpp`（异步 resize）
- `tests/unit/ui/async_layout_tests.cpp`
- `tests/perf/resize.cpp`
- `tests/manual/resize_stress.md`

**类/函数**

- `LayoutScheduler`：latest-wins、epoch、`stop_token` 取消。
- `LayoutSnapshot` 持久树/结构共享；`LayoutResult` 原子提交。
- `ViewportState`、`resizeTransform`、`layoutPending`。
- UI-affinity 整窗回退时间片布局。
- swapchain 异步重建、`VK_ERROR_OUT_OF_DATE_KHR`。

**验收**

- resize 时视口立即更新；UI 线程无全量布局。
- 连续 resize 不排队、不提交过期结果。
- 布局未完成时视觉/命中一致。
- 压力测试无撕裂/花屏/泄漏。

**已完成（第一段：交互式缩放节流重排）**

- `IInputSink::onResizeSession(bool)` + Win32 `WM_ENTERSIZEMOVE`/`WM_EXITSIZEMOVE`：
  用户拖动边框期间，`publishViewport()` 只更新客户区属性并把新尺寸交给渲染线程
  （交换链立即重建，渲染线程按新视口重放上一帧），布局由帧循环按 `kLiveRelayoutMs`
  （30 ms）节流，永远使用最新尺寸；松手时补一次完整布局。
- 非交互式尺寸变化（程序化 `setSize`、最大化等）走帧循环合并：`layoutPending_` 只
  让帧循环做一次布局，期间到达的多个 `WM_SIZE` 自动合并。
- 节流被推迟时用 `IWindow::requestFrameAfter()` 安排一次延迟帧请求，尺寸停下来时
  也一定会补上布局，不在消息循环里空转。
- `Window::writeClientSize()` 现在无条件 `invalidateMeasure()`：值来自平台时也要让
  下一次布局重新测量（此前依赖"紧接着一定有一次布局"这个隐含前提）。

**实测（Release，`control_gallery` 640×780 → 变尺寸，60 次）**

| 路径 | 吞吐 | 每帧 UI 工作 |
| --- | --- | --- |
| 交互式缩放（节流 30 ms，缓存命中） | **151 次/秒** | 约每 30 ms 一次布局 + 场景重建（6.8 ms） |
| 程序化缩放（缓存命中） | 148 次/秒 | 同上 |
| 冷路径（从未布局过的宽度） | 40 次/秒 | 文本布局 13 ms + 首次工作 |
| 改造前（同步呈现、逐封重排） | 18.9 次/秒 | 布局 18 ms + 呈现阻塞 16.6 ms |

**剩余债务**

- 场景构建的图集快照已经修掉（原来每帧、每个文本块都整页复制一次像素）。缓存命中后
  每次尺寸变化约 6.8 ms；**冷路径**（拖动时第一次遇到的宽度）约 24.9 ms，主要花在
  每个文本块对新宽度做一次文本布局（16 × 0.84 ms ≈ 13 ms）以及该尺寸下的首次工作。
- 拖动期间若要同时做到"完全跟手 + 内容实时重排"，需要把布局移出 UI 线程（本步的
  多线程部分），代价是控件树要能跨线程访问。

**已完成（第二段：布局代价复核 + 观测 API）**

- `Window::layoutPending()` 公开（`include/jewel/ui/window.hpp` + `src/ui/window.cpp`）：
  骨架屏/诊断/压测脚本可读，也是将来异步管线的入口条件。
- `produceFrame()` 在 `LogLevel::Debug` 打印每次布局耗时与 `LayoutStats{nodes, measured, reused}`。
- 复核了上表"冷路径 24.9 ms"的现状：`control_gallery`（24 节点）连续 resize 的实际布局耗时是
  **0.024–0.159 ms**（Release，16 次采样），冷路径早已被文本布局缓存与图集快照修复消掉；剩下
  的 6.8 ms/次是场景重建（不在布局里）。

**为什么异步部分没有动**

- 控件 `measure()`/`arrange()` 是虚函数且读写控件状态，属于 UI-affinity；`LayoutSnapshot` 目前是
  **布局后**的检查用快照，不是驱动布局的输入。真正的异步布局要先有 `LayoutNode` 纯 measure API
  （与 S8 自定义控件契约同一件事），否则只能做一个把 0.15 ms 搬到 worker 的调度器。
- `TextLayout::create` 已线程安全（`LayoutCache`/`ShapePlanCache`/`FontManager` 都有互斥量），
  所以障碍只在控件树访问本身。
- 结论：异步布局的触发条件改成"布局真的成为瓶颈"（数千节点、每帧新建文本）。在那之前优先做
  大内容侧的工作（增量压平/虚拟化，S7.4 并行录制）。

### S7.3 多窗口与服务

**目标**：Application 作为应用实体，多窗口共享设备/UI 线程。

**新增/修改文件**

- `include/jewel/ui/service.hpp`
- `src/ui/application.cpp`（扩展）
- `src/ui/window_registry.cpp`
- `src/ui/service.cpp`
- `src/render/vulkan/device.cpp`（共享设备）
- `tests/unit/window/multi_window_tests.cpp`
- `samples/multi_window.cpp`

**类/函数**

- `Application::windows()`、窗口注册/跟踪、退出策略。
- `Service` 生命周期、`onStart/onStop`。
- 多窗口共享 Vulkan 设备，每窗口独立 swapchain。
- 最后一个窗口关闭/后台驻留策略。

**验收**

- 4 窗口共享设备；关闭无资源泄漏。
- 多窗口各自 DPI/动画/输入正确。
- 服务停止顺序确定。

### S7.4 bindless、并行录制、批处理优化

**目标**：达到 draw call/CPU 帧预算。

**新增/修改文件**

- `src/render/vulkan/descriptor_heap.cpp`
- `src/render/vulkan/bindless.cpp`
- `src/render/vulkan/secondary_command_buffer.cpp`
- `src/render/vulkan/frame_graph.cpp`
- `src/render/batcher.cpp`
- `src/render/vulkan/pipeline_cache.cpp`
- `tests/perf/batching.cpp`
- `tests/perf/multithread_record.cpp`

**类/函数**

- `DescriptorHeap`、bindless 纹理索引。
- 并行次级命令缓冲、chunk 状态、屏障边界。
- 静态/动态批处理、实例环缓冲。
- 管线缓存持久化/异步编译。
- 无 bindless 降级。

**验收**

- 4K@120Hz 目标场景达标；draw call ≤32/64。
- 4 线程并行录制无验证层错误。
- 无 bindless 设备功能完整。

**实测（先量再动工，Release / GTX 1060 / 4K 目标 / 200 张卡片，`[perf][batch]`）**

| 场景 | 绘制调用 | 编码一帧 |
| --- | --- | --- |
| 基线（4K 目标 + 1 张小卡） | 1 | 360–393 µs（清屏 + 上传 + 提交等待） |
| 200 张卡，无剪切（整屏合成一批） | 1 | 1173 µs |
| 200 张卡，逐张不同剪切矩形 | 200 | 1071 µs（**差值在噪声内**） |
| 填充 + 边框，按通道分组 | 2 | 2455 µs |
| 填充 + 边框，逐张卡片交替 | 400 | 2603 µs（**+0.31–0.37 µs/次**，含切换管线） |

四条结论，直接改写了本步的范围：

1. **只改剪切状态的额外绘制调用测不出成本**：199 次 `vkCmdSetScissor` + `vkCmdDraw` 的
   差值在 ±100 µs 噪声内。批次里唯一可测的单次成本是"绘制 + 切换管线"，约 0.3 µs。
2. **绘制调用不是瓶颈**：计划自己的验收线是 ≤32/64 个绘制调用，按 0.3 µs 算是 10–20 µs，
   即一帧的 0.1%。4 线程并行录制的分发与汇合成本就在这个量级，**测不出收益**，因此本步
   不实现次级命令缓冲的并行录制；验收线"4 线程并行录制"随之作废。
3. **批处理已经接近最优**：真实显示列表按通道分组，2000 个条目只出 2 个绘制调用
   （`sdf_batch.cpp`）。只有逐控件的 fill/border/shadow 交替才会把批次拉到 3N——而那是
   UI 层发布条目的方式问题，不是合批算法问题。
4. **时间是着色**：200 张卡在 4K 上约 800 µs，占整帧 66%；清屏 + 上传 + 提交等待占 31%。
   要提速得压片元成本（按材质/绘制部位特化着色器、减少过度绘制），那是 S7.5 的方向，
   不是合批也不是并行录制。

`tests/perf/batching.cpp` 把上面这张表变成回归门槛：绘制调用数跟随状态切换而不是条目数，
每额外一次"绘制 + 切换管线"必须 < 1 µs，两百个绘制调用的一帧必须 < 8 ms。

**已完成（着色成本 + 图像采样）**

- **着色**：把只依赖实例的圆角半径夹取从片元着色器搬到顶点着色器（`nointerpolation`
  传递）。A/B 实测（4K / 200 张卡片 / 6.9 Mpx）1125–1173 µs → 804–862 µs，中位数 −17%；
  圆角平滑（每像素三次 `pow`）的额外成本从 +26 µs 降到噪声级。片元着色器里剩下的每像素
  除法只有抗锯齿覆盖带那一处，再压要靠减少写出的字节而不是指令。
- **图像**：图像纹理从"每个（飞行槽、图像槽）一个描述符集"改成场景描述符集里的一段
  数组（binding 3，64 槽 + binding 4 共享采样器），槽位由推送常量给出。
  - 一帧可同时采样的不同位图从 16 张提到 64 张；此前第 17 张起会被静默丢弃。
  - 换图不再绑描述符集、不再重推管线：`batch.cpp` 只在槽位变化时重推一次推送常量，
    `boundPipeline` 保持有效。
  - 没有引入任何新的设备特性：槽位仍在 `BatchKey` 里，同一批的实例共用一个槽，
    因此数组下标是一致的；真正的 bindless（槽位来自实例、非一致索引）需要
    `shaderSampledImageArrayNonUniformIndexing`，而它换来的只是把 ≤16 次换图合并掉，
    按 0.3 µs/次算是几微秒——不做。
- 端到端校验：`[golden][ui]` 新增"一帧采样远超十六张不同的图"（24 张 1×1 位图各落
  自己的颜色，`built.images.size() == 24`、`dropped == 0`）。

### S7.5 GPU SDF 可选加速

**目标**：大/动态/冷启动路径的 GPU compute 加速。

**新增/修改文件**

- `src/render/vulkan/sdf_compute.cpp`
- `src/render/sdf_policy.cpp`
- `shaders/sdf.comp.hlsl`
- `tests/perf/gpu_sdf.cpp`
- `docs/design/02-graphics.md`（阈值更新）

**类/函数**

- `SdfPolicy`：按分辨率/未命中路径数/设备能力选择 CPU/GPU。
- GPU compute 写 R8 图集，同编码/缓存键。
- 失败回退 CPU。

**验收**

- GPU/CPU SDF 视觉一致；无回读。
- 大路径/动态路径基准优于 CPU。
- 不支持 compute 时自动回退。

---

## 阶段 8：打磨、无障碍与发布（M7）

### S8.1 IME、无障碍、键盘导航

**新增/修改文件**

- `src/platform/win32/win32_ime.cpp`
- `src/platform/win32/win32_accessibility.cpp`
- `include/jewel/ui/automation.hpp`
- `src/ui/accessibility.cpp`
- `include/jewel/ui/controls/text_box.hpp`（IME 扩展）
- `tests/manual/ime_cjk.md`
- `tests/unit/ui/accessibility_tests.cpp`

**功能**

- TSF/IME 组合、候选窗定位、提交/取消。
- UIA 名称/角色/值/模式。
- 键盘导航、焦点可视化、屏幕阅读器。

**现状与衔接**：IMM32 路径已完成（M3 的 TextBox：组合串就地显示 + 下划线、
`WM_IME_SETCONTEXT` 关掉输入法自己的组合窗、组合窗与候选窗都跟随
`Widget::reportImeCaret()`）。按当前设计，框架**不解释输入方式**：组合、候选、翻页都归
输入法，框架只做两件事——把提交后的文字送进控件、把组合串拿来就地显示，并把光标矩形
交给系统。TSF 若要落地，替换的只是**输入通道**（`ITfTextInputProcessorEx` +
`ITfThreadMgr`/`ITfDocumentMgr` + `ITextStoreACP`），候选窗位置仍由同一条"控件报告光标
矩形"的链路回答（`ITextStoreACP::GetTextExt` 返回该矩形），`IWindow::setImeCaretRect()`
因此是平台的唯一入口，TSF 激活失败时回退 IMM32，UI 层不需要改。落地前可先把 TextBox 的
“文本 + 光标 + 选区 + 光标矩形”抽成一个小接口，`ITextStoreACP` 届时直接实现它。

**验收**

- 中/日/韩 IME 组合正确。
- 键盘可完成主要流程；UIA 树可读。
- 高对比度/减弱动效/缩放正确。

### S8.2 Golden、性能、模糊测试门禁

**新增/修改文件**

- `tests/golden/**`（补齐矩阵）
- `tests/perf/**`
- `tests/fuzz/**`
- `scripts/run_golden.ps1`
- `scripts/run_perf.ps1`
- `.github/workflows/ci.yml`（或等价 CI）

**功能**

- Golden：MD3/Fluent2 × Light/Dark/HighContrast × DPI。
- Perf：4K@120、启动、内存、draw call。
- Fuzz：路径/布尔/SVG/输入。
- 无 GPU CI 使用 lavapipe/SwiftShader。

**验收**

- 全部测试纳入 CI；性能回归阈值生效。
- 72 小时压力测试零验证层错误。
- 参考图变更需人工确认。

### S8.3 打包、ABI 与许可证

**新增/修改文件**

- `cmake/JewelConfig.cmake.in`
- `cmake/Packaging.cmake`
- `cmake/InstallHeaders.cmake`
- `THIRD_PARTY_NOTICES.md`
- `LICENSE`（如确定）
- `docs/BUILDING.md`
- `docs/API_STABILITY.md`

**功能**

- `find_package(JewelUI CONFIG)`；安装 headers/libs/PDB/CMake config。
- 静态库默认；共享库 ABI 检查可选。
- FreeType/HarfBuzz/Vulkan 许可证打包。
- 版本宏/SemVer/扩展 API 版本。

**验收**

- 干净安装后示例可构建运行。
- 发布包包含许可证与 CMake config。
- 体积预算：静态库 ≤12MB，示例 ≤8MB（不含字体）。

### S8.4 示例、文档与发布检查

**新增/修改文件**

- `samples/counter/`
- `samples/gallery/`
- `samples/custom_theme/`
- `samples/multi_window/`
- `docs/GETTING_STARTED.md`
- `docs/DESIGN.md` 文档索引
- `CHANGELOG.md`

**功能**

- 计数器、表单、动画、SVG 图标、多窗口、主题切换示例。
- 快速开始、构建、部署、已知限制。
- 发布检查清单与变更日志。

**验收**

- 示例全部构建运行；`main` 保持一行。
- 文档索引/链接有效；发布检查通过。
- 首个可发布设计预览版本打 tag。

---

## 5. 建议的首批任务

按顺序开始，不跳步：

1. **S0.1** 工程骨架与构建矩阵。
2. **S0.2** Object/Ref/Result/Log。
3. **S0.3** Property/Collection/Binding/Computed。
4. **S0.4** Dispatcher/Scheduler/Task/FrameClock。
5. **S0.5** Platform API + Win32 窗口壳。
6. **S0.6** Render API + Vulkan 清屏。
7. **S0.7** Application/CommandLine/最小 Window。

S0.7 完成后，`main` 一行启动、窗口出现、清屏成功，才进入图形/文本/UI 的并行开发。

---

## 6. 风险与前置决策

| 风险 | 影响 | 计划中的应对 |
| --- | --- | --- |
| FreeType/HarfBuzz 源码裁剪与构建复杂度 | M2 延期、二进制膨胀 | S2.1 单独成步；先跑通全量，再逐模块裁剪；CI 校验符号 |
| Vulkan 驱动差异/无 GPU CI | 花屏、Golden 不稳定 | 特性分层、lavapipe/SwiftShader、验证层、设备矩阵 |
| 路径布尔数值鲁棒性 | 几何错误/崩溃 | S5.3 定点吸附 + 扫描线 + 随机模糊测试；失败回退 SDF CSG |
| 异步布局快照 API 对自定义控件不友好 | 生态适配成本 | S3.3 先落地快照结构；S7.2 提供 UI-affinity 回退；S8 前完成 `LayoutNode` API 评审 |
| DWM 版本/分层窗口限制 | 窗口背景/透明不可用 | S7.1 能力探测 + Win10 回退；文档明确限制 |
| 设计语言包/模板 API 膨胀 | 维护/ABI 风险 | S4.4/S4.6 后冻结模板 API；每版本回归双风格 Golden |
| 性能预算被后期效果拖垮 | 120Hz 不达标 | M1/M4/M6 每阶段跑 Perf；S6.4/S7.4 设门禁 |

### 6.1 需要尽早确认的决策

1. `fd2` 是否确定为 Fluent Design 2（当前按 Fluent2 解释）。
2. 首批发布是否只支持 Windows x64（当前计划按此执行，其他平台留接口）。
3. 是否随框架提供图标字体/默认字体（影响 S4/S8 资源打包）。
4. 自定义控件 `LayoutNode` 纯快照 API 的公开形态（影响 S7.2 与 S4.5）。
5. 静态库为默认交付；共享库 ABI 是否作为首个发布目标。

---

## 7. 进度记录方式

- 每个步骤完成后，在本文对应标题下追加 `状态：完成（commit <hash>）`。
- 设计偏差先更新 `docs/design/**`，再改实现；不允许代码与设计长期分叉。
- 每个里程碑结束运行一次完整验证：

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug --output-on-failure
```
