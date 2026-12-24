# 03 · 渲染器：Vulkan、多线程录制与合成

本分册定义 JewelUI 的 GPU 渲染后端。目标是在 Windows 上以 Vulkan 获得稳定、可预测的帧时间，并为其他图形后端保留抽象边界。

---

## 1. 目标与能力分层

### 1.1 目标

- Vulkan 1.3 为首选，Vulkan 1.2 为最低要求。
- UI 线程与渲染线程严格分离；渲染线程内部并行录制。
- 实例化合批 + 绑定无关纹理，静态界面 draw call 控制在两位数。
- 所有 SDF/文本/图像绘制进入统一管线；模糊/亚克力为合成器一等能力。
- 设备丢失、驱动差异、窗口重建均可恢复。

### 1.2 特性分层

| 层级 | 能力 | 缺失时的降级 |
| --- | --- | --- |
| Baseline | Vulkan 1.2、render pass、二值信号量、普通描述符集 | — |
| Enhanced | Vulkan 1.3、动态渲染、`synchronization2`、时间线信号量 | 回落 render pass / fence |
| Bindless | `VK_EXT_descriptor_indexing`、`VK_KHR_buffer_device_address` | 有界描述符集 + 纹理槽 LRU |
| FastPath | `VK_EXT_descriptor_buffer`、`VK_KHR_dynamic_rendering_local_read`、`VK_KHR_present_wait` | 传统更新/拷贝/呈现 |
| Optional | `VK_EXT_memory_budget`、`VK_EXT_pipeline_creation_cache_control`、`VK_EXT_rasterization_order_attachment_access` | 估算预算/同步编译/拷贝回读 |
| GPU SDF | 可用 compute 队列 + storage image write；按尺寸/动态性启用 | CPU 工作线程烘焙 + 上传 |

设备选择：

- 优先独显；允许用户/应用覆盖（`ApplicationOptions::preferredDevice`）。
- 评分：必需特性满足 > 显存 > 是否独显 > 队列族完备性。
- 记录设备名、驱动版本、API 版本到日志与崩溃报告。

### 1.3 后端抽象

- 内部接口 `IRenderDevice`、`ISwapchain`、`IFrameEncoder` 位于 `src/render/api`，不出现任何 Vulkan 类型。
- Vulkan 实现为 `VulkanDevice`；UI/合成层只依赖抽象接口与不可变 `SceneSnapshot`。
- 未来 D3D12/Metal 后端实现同一接口；公开 API 只暴露 `RenderBackend` 选项，不暴露后端类型。
- 抽象接口不是稳定 ABI；第三方后端需随 JewelUI 版本编译。

---

## 2. 初始化与设备

```text
VulkanLoader（内部动态加载 vulkan-1.dll）
  └─ VkInstance（验证层仅 Debug；调试回调）
       └─ VkSurfaceKHR（每窗口，渲染线程通过平台接口创建）
            └─ VkPhysicalDevice（能力探测 + 评分）
                 └─ VkDevice（图形/计算/传输队列）
                      ├─ VmaAllocator（内部分配器）
                      ├─ PipelineCache（磁盘持久化）
                      ├─ DescriptorHeap（bindless）
                      └─ Swapchain（每窗口）
```

要点：

- 公开头文件不出现 `Vk*`；Vulkan 头文件仅存在于 `src/render/vulkan`。
- 实例/设备创建在渲染线程；窗口 surface 由渲染线程使用平台提供的 HWND 创建（HWND 仅作为值参数，不在渲染线程做窗口状态变更）。
- 验证层 + `VK_EXT_debug_utils` 仅在 Debug；Release 可选用轻量错误检查。
- 设备特性通过 `VkPhysicalDeviceFeatures2` 链查询，不做"全部开启"。

### 2.1 队列

| 队列 | 用途 | 要求 |
| --- | --- | --- |
| Graphics | 主渲染、UI 合成 | 必须 |
| Compute | 模糊金字塔、可选 GPU SDF 生成（见 02 §3.9） | 可选，缺失则用图形队列 |
| Transfer | 上传（若独立） | 可选，缺失则用图形队列 |

- 每帧等待上一帧时间线值；队列提交串行化由渲染线程保证。
- 上传优先使用独立传输队列 + 时间线信号量；否则在图形队列开头批量拷贝。

### 2.2 交换链

- 每窗口一个 `Swapchain`；`VK_PRESENT_MODE_FIFO` 默认，`MAILBOX` 可选（低延迟）。
- 格式优先 `B8G8R8A8_SRGB` / `R8G8B8A8_SRGB`；HDR 显示器可选 `R16G16B16A16_SFLOAT` + scRGB。
- 最小图像数 = `minImageCount + 1`，上限 3；`oldSwapchain` 复用重建。
- 尺寸为 0（最小化）时暂停渲染；恢复时重建。
- 窗口 resize/DPI 变化时，UI 线程立即发布新 `ViewportState`；渲染线程异步重建/更新 swapchain，**不等待布局**。
- 连续 resize 合并为最新视口；旧 swapchain 用 `oldSwapchain` 复用，必要时延迟到下一帧重建。
- `VK_ERROR_OUT_OF_DATE_KHR` / `VK_SUBOPTIMAL_KHR` 由渲染线程自行重建；UI 线程只更新逻辑尺寸。
- 颜色空间：SDR 用 sRGB；HDR 查询 `VK_EXT_swapchain_colorspace`。

### 2.3 当前实现范围（M0-S0.6，绘制能力更新至 M1-S1.4）

S0.6 打通"设备 → 交换链 → 命令提交 → 呈现"的最小闭环；S1.4 起同一帧里先清屏、再画实例化的 SDF 批次。接口按目标形态定义，未实现的部分不声明。

| 能力 | 已实现 | 待补齐 |
| --- | --- | --- |
| 加载器 | 进程内动态加载 `vulkan-1.dll`，`vkGetInstanceProcAddr` 解析全局/实例/设备入口，缺失时给出缺失函数名 | — |
| 实例 | 校验层 + `VK_EXT_debug_utils`（Debug 默认开，Release 可经 `DeviceDesc` 打开）；`VK_KHR_surface`、`VK_KHR_win32_surface` | 轻量错误检查后端（Release） |
| 物理设备 | 评分（独显 +1000、显存、名字匹配 `preferredDevice`）；要求图形队列且能向该 surface 呈现；拒绝 CPU/OTHER 设备 | 计算/传输队列分离（M1） |
| 逻辑设备 | 单队列族（图形 + 呈现），开启 `dynamicRendering`、`synchronization2` | 时间线信号量、独立传输队列 |
| 交换链 | `B8G8R8A8_SRGB`→`R8G8B8A8_SRGB` 优先，`minImageCount + 1` 上限 3，FIFO 默认 / 非 vsync 时 MAILBOX，`oldSwapchain` 复用重建，`OUT_OF_DATE`/`SUBOPTIMAL` 自愈 | HDR（`R16G16B16A16_SFLOAT` + scRGB）、多窗口并发呈现 |
| 帧 | 三帧在飞，每帧独立命令池/命令缓冲/二值信号量/栅栏 | 时间线信号量、上传切片、次级命令缓冲并行录制 |
| 绘制 | 动态渲染；清屏三角形（推送常量）+ 实例化 SDF 四边形，布局 `UNDEFINED → COLOR_ATTACHMENT_OPTIMAL → PRESENT_SRC_KHR`（离屏目标转 `TRANSFER_SRC_OPTIMAL`） | 图层、背景效果、MSAA 路径 |
| 离屏 | `createOffscreenTarget()`/`encodeOffscreen()`/`readPixels()`：`R8G8B8A8_SRGB` 附件 + 宿主可见回读缓冲，一次同步提交 | 分层渲染、缩放、HDR |
| 着色器 | `clear.hlsl` 与 `ui.hlsl` 经 DXC 离线编译为 SPIR-V 并嵌入二进制 | 管线缓存持久化、异步编译 |
| 诊断 | 校验层消息转 `jewel::log`；`validationErrorCount()` 供测试断言；`isDeviceLost()` 检测设备丢失 | `FrameStats`、GPU 时间戳 |

实现约定：

- **要求 Vulkan 1.3**：动态渲染按核心特性使用，`VK_KHR_dynamic_rendering` 扩展路径与 render pass 回退随完整渲染器（M1）落地；低版本设备在 `initialize()` 返回明确错误而不是崩溃。
- **设备延迟创建**：呈现支持必须针对具体 surface 校验，因此 `initialize()` 只建实例；逻辑设备在第一个 `createSwapchain()` 时创建（设计 §2 的 surface → 物理设备 → 设备顺序）。M0 只支持同一队列族呈现的窗口，多窗口共享设备在 M1 补齐。
- **渲染线程独占**：`initialize()` 记录调用线程，`createSwapchain`/`encodeFrame`/`waitIdle` 在其它线程调用会抛 `LogicError`。UI 线程只通过 `SceneSnapshot` 与 `ISwapchain::requestResize` 发布数据。
- **表面归平台层**：`ISwapchain` 通过 `IWindow::createSurface(VkInstance)` 拿到不透明句柄，渲染后端不出现任何 OS 头文件。
- 设备丢失：任一调用返回 `VK_ERROR_DEVICE_LOST` 即置位 `isDeviceLost()`；恢复方式为 `shutdown()` + `initialize()` + 重建交换链（自动恢复在 M1 的渲染循环里实现）。

---

## 3. 帧生命周期

```text
UI 线程                                 渲染线程
  │ build snapshot（不可变）               │
  ├────────────── 三缓冲交换 ────────────►│
  │                                        │ 1. 等待 frame N-2 完成
  │                                        │ 2. 获取 swapchain 图像
  │                                        │ 3. 上传实例/uniform/纹理
  │                                        │ 4. 构建批次与裁剪
  │                                        │ 5. 并行录制次级命令缓冲
  │                                        │ 6. 提交（时间线信号量）
  │                                        │ 7. 呈现
  │◄──────────── 帧反馈（统计/时间）───────┤
```

- **帧快照**：UI 线程每帧产出一个 `SceneSnapshot`；渲染线程只消费最新快照。若渲染滞后，旧快照被丢弃（合并），不排队。
- **三缓冲**：`SnapshotSlot[3]` + 原子索引；写入者不阻塞读者。
- **帧上下文**：每帧独立命令池、实例缓冲切片、uniform 切片、描述符缓冲切片；`framesInFlight = 3`。
- **呈现延迟**：默认 2 帧；`present_wait` 可用时精确控制。
- **省电**：无脏区/动画/输入时跳过构建与提交，仅按需呈现。
- **S1.4 现状**：`SceneSnapshot` 仍是语义快照（携带 `Shape`/`Brush`），扁平化为实例与批次在渲染线程内完成（纯 CPU、无 GPU 依赖，可在任意线程调用）；S3.4 的 DisplayList 落地后，扁平化前移到 UI 线程，渲染线程只消费实例与批次。快照通过 `encodeFrame()` 的常量引用同步传入，三缓冲快照槽位随多线程录制一起补齐。
- **按表面调度**：普通窗口同步首帧走 `renderOnce`，后续通过 `submitScene` 异步提交完整快照。
  只有收到新场景、尺寸或清屏色变化的表面才重新编码并请求下一帧，静止窗口不跟随其他窗口刷新。
  同步整帧会取代同一表面尚未消费的旧快照，透明分层窗口仍同步整帧读回。

### 3.1 增量重绘（M5 修正）

交换链图像的内容不保证跨帧保留（驱动可能把它换给别的窗口），所以"只重画变化的部分"必须有
一张常驻的场景纹理：

```text
每帧：
  ├─ 整屏重绘（首帧 / 尺寸变化 / 声明整屏作废 / 含模糊合成组）
  │    · 场景纹理 loadOp=DONT_CARE，整屏清成背景色，画全部条目
  └─ 增量重绘
       · 场景纹理 loadOp=LOAD（保留上一帧），只把脏区清成背景色
       · 条目批次、图层合成的剪刀矩形都与脏区求交，脏区外一个像素都不写
  └─ 把场景纹理整块 vkCmdCopyImage 到当前交换链图像 → 呈现
```

- 脏区来源是 `SceneSnapshot::damage`（UI 层按绘制指令累计，见 05 §8.4）。空脏区连绘制都
  跳过，只做一次拷贝。
- 同一表面只保留最新的待呈现内容，但脏区相对上一次**构建**而非上一次**呈现**。
  覆盖待呈现快照时保留新旧两个包围盒，连续覆盖时先合并历史范围，避免无限累积。
  普通窗口提交时向外多留一个设备像素覆盖抗锯齿边缘。整屏失效、纪元、视口、DPI 或背景变化、
  上次编码失败或上一帧含模糊组时，下一次提交整屏绘制。
- **为什么必须常驻纹理**：增量帧沿用上一帧的像素，而交换链图像的数量与复用顺序由驱动决定，
  把"上一帧"寄存在交换链图像上会在第二张图像上读到两帧前的内容。
- 场景纹理按交换链尺寸与格式创建，交换链重建（缩放、DPI、表面失效）时一并销毁，下一次
  渲染自动退回整屏重绘。
- **模糊合成组整屏重绘**：组模糊与背景模糊把影响范围扩到条目包围盒之外（模糊支撑约 3σ），
  脏区算不准；这类帧直接整屏重绘。代价可控——模糊组本身就要额外若干遍全屏绘制。
- **脏区分散时分趟绘制**：`DamageRegion::rects` 里不超过 4 块、且并集面积超过两块面积之和的
  两倍时，按矩形各画一趟，而不是用一个并集剪刀把中间没变的区域一起重画（两个相隔很远的控件
  同时动画时，并集会横跨大半屏）。条目重叠或太碎时退回一趟并集——分别绘制只会把重叠部分画
  两遍。
- 交换链图像需要 `VK_IMAGE_USAGE_TRANSFER_DST_BIT`（能力不支持时退回"直接画进交换链"）。
- 后向模糊读的是"父目标当前内容"：脏区外是上一帧的成品像素，脏区内按同一绘制顺序重建，
  与整屏重绘等价——这也是模糊组要整屏重绘的另一个原因（避免半成品被采样）。
- 离屏目标（`encodeOffscreen`）使用同一套判定：脏区非空且已有内容时只更新脏区，因此
  `tests/golden/device/incremental_repaint.cpp` 能拿"增量帧"与"整屏重绘"逐像素比对。
- `IRenderDevice::lastPass()` 报告最近一帧是整屏还是只画了脏区、画了几趟、以及脏区矩形；
  整屏与增量在像素上完全一样，测试靠它确认增量路径真的被走到。

---

## 4. 场景与绘制项

```cpp
struct ViewportState {
    Size size;                               // 客户区，DIP
    float dpiScale = 1.0f;
    std::uint64_t epoch = 0;                 // resize/DPI 代数
};

struct SceneSnapshot {
    FrameId frame;
    FrameTime time;                          // 与 UI 共享的单调时间
    ViewportState viewport;                  // 最新视口；先于布局更新
    Size layoutSize;                         // 场景当前使用的布局尺寸
    std::vector<Layer> layers;              // 合成层（含背景效果）
    std::vector<DrawItem> items;            // 扁平绘制项（按层内顺序）
    AnimationChannelTable channels;         // 合成器动画通道
    GradientTable gradients;                // 新增/更新的渐变 LUT
    DamageRegion damage;                    // 脏区（用于背景缓存失效）
};
```

绘制项类型：

| 类型 | 内容 | GPU 形式 |
| --- | --- | --- |
| `ShapeItem` | 形状实例 + 画刷 + 裁剪 | 实例化四边形 |
| `GlyphItem` | 图集页、UV、位置、颜色 | 实例化四边形 |
| `ImageItem` | 纹理索引、UV、九宫格/平铺 | 实例化四边形（落地版并入 `ShapeItem`，见 §6.4） |
| `LayerBegin/End` | 透明度、模糊、裁剪、遮罩 | 离屏附件 |
| `BackdropItem` | 模糊/亚克力参数、区域 | 背景捕获 + 模糊 |
| `CustomItem` | 内部扩展（调试/未来） | 自定义管线 |

M3-S3.4 落地后的 C++ 结构（`src/render/api/scene.hpp`）：

- `SceneSnapshot` = `clearColor` / `epoch` / `viewport` / `layoutSize` / `dpiScale` / `items` / `layers` / `glyphs` / `atlasPages` / `channels` / `gradients` / `damage`。
- 图层用 `parent` 表达嵌套，`kRootLayer` 表示目标本身。每层分别记录形状区间 `firstItem/itemCount` 和字形运行区间 `firstGlyphRun/glyphRunCount`，压平后换算成两套实例区间。即使背景模糊层没有形状，也要先画完它之前的文字再捕获背景，不能把所有字形推到帧末。
- `DamageRegion{entireTarget, bounds, rects}`；UI 侧默认整屏，`SceneBuildOptions::incrementalDamage` 打开后取录制 damage。
- `channels`/`gradients` 仍是空占位表，等合成器（M6-S6.5）；`FrameId`/`FrameTime` 与 `ViewportState` 的封装随帧循环（M5）加入。图片以 `ShapeItem` + `ImageBrush` 表达（§6.4），压平期把位图收进 `BuiltScene::images`，后端为每个（飞行槽、图像槽）准备描述符集。

### 4.1 实例数据（Shape）

S1.4 落地、S1.5 扩展后的布局（`src/render/api/instance.hpp` 与 `shaders/ui.hlsl` 的 `Instance` 逐字段对应，`static_assert` 锁定 480 字节与每 16 字节偏移）：

```text
struct InstanceData {           // 480 字节，16 字节对齐
    float localBounds[4];       // x, y, w, h（局部空间，未变换）
    float radii[4];             // 圆角：左上、右上、右下、左下
    float smoothing[4];         // 逐角平滑，顺序同上
    float transform[4];         // 2x2 线性部分，列主序 m11 m12 m21 m22
    float translation[4];       // dx, dy, opacity, 保留
    float edges[8][4];          // 凸多边形半平面：nx, ny, offset, 切线原点
    float stopColors[4][4];     // 渐变停止色，线性直通 alpha
    float stopOffsets[4];       // 停止位置，升序
    float axis[4];              // 线性：start.xy/end.xy；径向：center.xy/radius.xy
    float extra[4];             // 径向焦点.xy、spread、有效停止数
    float stroke[4];            // 描边宽度、dash 段数、dash 相位、标志位
    float dashPattern[4];       // on/off 段长
    float borderWidths[4];      // 上、右、下、左
    float borderColors[4][4];   // 上、右、下、左
    float edgeStarts[8];        // 每条多边形边起点的累计弧长
    float metrics[4];           // x：轮廓周长
};
```

标志位：bit 0 表示描边宽度不随形状缩放，bit 1..4 分别是上/右/下/左四条边框的非缩放标志，bit 5 表示边框条目携带纯色填充。

- 后续里程碑增补 `lutOffset`、`textureIndex`、`clipState`、`edgeBrush` 等字段时按 16 字节对齐追加，`static_assert` 同步更新。
- 实例写入**每帧环形缓冲**（host-visible + 持久映射，`VK_BUFFER_USAGE_STORAGE_BUFFER_BIT`），三帧在飞各持一个槽位，避免每帧分配。
- 大形状不拆分网格；四边形在顶点着色器中按局部包围盒（外加 AA padding）展开，片元求 SDF。
- 局部坐标到屏幕的缩放用于解析抗锯齿宽度（见 6.2）：片元用 `d = sdf(local)` 的屏幕导数 `length(float2(ddx(d), ddy(d)))` 作为一像素对应的距离，旋转/非均匀缩放自动正确。

### 4.2 文本实例

S2.3 落地的布局（`src/render/api/instance.hpp` 与 `shaders/text.hlsl` 的 `Glyph` 逐字段对应，`static_assert` 锁定 80 字节）：

```text
struct GlyphInstance {          // 80 字节，16 字节对齐
    float rect[4];              // 字形自身空间的 x, y, w, h
    float uv[4];                // u0, v0, u1, v1
    float transform[4];         // 2x2 线性部分，列主序 m11 m12 m21 m22
    float color[4];             // 直通 alpha 画刷色
    float translation[2];       // 线性变换后的场景偏移（DIP）
    uint32 layer;               // 图集数组层
    uint32 flags;               // GlyphFormat，与特化常量一致
};
```

- 场景侧的表达是 `GlyphItem{format, clip, glyphs}` + `AtlasPageSnapshot`；`GlyphQuad` 携带自身空间的 `bounds`、`uv`、`transform`、颜色与层号，旋转/缩放/镜像都只改 `transform`。
- **相同绘制位置的字形按 (格式, 裁剪) 合批**：图集页是纹理数组的一层，`layer` 存在实例里，所以换页不打断批次。形状与字形按 `glyphPositions` 交错，录制时按合成层区间切分跨层批次。
- 字形通道使用独立管线（`shaders/text.hlsl`）、独立实例缓冲与描述符集；`GLYPH_FORMAT` 是唯一特化常量（0 覆盖、1 距离、2 彩色）。
- 图集绑定为两个 `Texture2DArray`（R8 用于覆盖/距离，RGBA8 用于彩色），层数 4；描述符集与形状通道共用布局（binding 0 实例缓冲、binding 1/2 图集）。
- 画刷目前是每字形直通色；渐变文字需要把画刷搬进实例，随富文本一起做。
- 顺序限制：`SceneSnapshot::glyphs` 画在 `items` 之后（文字总在最上层）。真正的交错顺序要等合成器的统一 item 流（M5），届时两套列表合并。

---

## 5. 合批与管线

### 5.1 批次键

S2.3 落地的键（`src/render/api/scene_builder.hpp` 的 `BatchKey`）：

```text
(BatchKey) {
    DrawKind          // Shape / Glyph：走哪套管线与实例缓冲
    SdfKind           // 形状：uber shader 的 SDF_KIND
    MaterialKind      // 形状：MATERIAL_KIND
    ShapePaint        // 形状：PAINT_KIND
    GlyphFormat       // 文本：特化常量 GLYPH_FORMAT
    imageSlot         // 形状：图像材质的纹理槽（描述符集按槽绑定）
    scissor           // 设备像素矩形 + 是否存在裁剪
}
```

排序稳定性：先按层序，再按管线，再按裁剪，最后按提交顺序（保证重叠正确）。

- `kind` 在键中最先比较，因此形状批次与字形批次永远不合并；两者是不同的管线和实例缓冲。
- **图集页不进入键**：页只是纹理数组的一层（`GlyphInstance::layer`），层号在实例里，所以同格式的字形无论分布在哪一页都保持提交顺序、不切批（10,000 字形混合两种格式仍是 2 个 draw）。
- **图像按槽进入键**：纹理改由描述符集绑定，同一张图因此可以在一个批次里重复使用，不同图像必须换批次（§6.4）。距离场贴图复用同一条槽（`SdfKind::Texture` 也绑槽位描述符集），因此「任意形状」的填充与图像画刷一样按槽切批。
- 后续里程碑往键里追加 `LayerId`（合成层）、`AtlasPage`（bindless 关闭时）与 `ClipState`（SDF 裁剪/遮罩），字段按追加顺序参与比较。

### 5.2 合批规则

- 相同管线 + 相同裁剪状态的相邻项合并为一个实例化 draw。
- 轴对齐矩形裁剪优先用 scissor；scissor 变化会切批。
- 任意 `Shape` 裁剪（圆角矩形/椭圆/圆/多边形/路径/布尔结果）用片元 SDF 或路径 SDF 纹理求值；相同 `ClipState` 内不额外切批，不同裁剪状态会切批；默认最多 8 个活动裁剪，超出转遮罩纹理。
- 复杂布尔 `GroupShape` 先烘焙为路径/遮罩并缓存，避免在片元着色器中遍历大表达式树。
- **文本按图集格式合批**：`(GlyphFormat, scissor)` 相同即合并；图集页是纹理数组的层，不切批。格式混排（灰度/SDF/彩色）最多各起一个批次。bindless 下不同格式也可合并（采样器数组），当前未启用。
- 图像按纹理索引合批；大图与小图分开。
- 形状与文本是两套管线、两套实例缓冲，`DrawKind` 保证两者永不合并；`SceneSnapshot` 目前先形状后文本（文本总在上层），阶段 5 由合成器的统一 item 流交错。
- 典型静态界面：背景层 1 draw + 内容层 3–8 draw + 文本 1–2 draw + 效果 2–4 draw。

### 5.3 Uber Shader

单一 HLSL 源（`shaders/ui.hlsl`），经离线编译为 SPIR-V；通过**特化常量**（`[[vk::constant_id]]`）生成有限变体：

| 特化常量 | 取值 | 状态 |
| --- | --- | --- |
| `SDF_KIND` | Box / Ellipse / ConvexPolygon | S1.4 已用（0/1/2） |
| `MATERIAL_KIND` | Solid / Linear / Radial | S1.4 已用（0/1/2） |
| `PAINT_KIND` | Fill / Stroke / Border | S1.5 已用（0/1/2）：描边带宽 `|sd| - w/2`；边框 = 外轮廓减内轮廓，逐边选色 |
| `CLIP_MODE` | None / Scissor / Sdf8 / Mask / Stencil | 未声明：矩形裁剪走动态 scissor，不需着色器变体；SDF 裁剪随裁剪栈（M2）引入 |
| `EDGE_MODE` | None / FourEdge | 由 `PAINT_KIND=Border` 覆盖，不再单独存在：四边独立边框就是"外轮廓 - 逐边内缩的内轮廓" |
| `TEXT_MODE` | Grayscale / Sdf / Color | 不存在：文本走独立管线（`shaders/text.hlsl`），变体由 `GLYPH_FORMAT` 特化，uber shader 不为文本增变体 |

- 变体数量控制在 ~64；未命中变体在后台异步编译，先用占位管线。
- 片元主流程：局部坐标 → SDF → coverage → 画刷采样 → 直通 alpha 输出（`SRC_ALPHA`/`ONE_MINUS_SRC_ALPHA` 混合）。
- 避免动态分支：材质/SDF 种类均为编译期特化；`PipelineCache` 以 `(格式, SDF_KIND, MATERIAL_KIND)` 为键惰性创建，只编译真正用到的变体。

### 5.4 绑定无关资源

- `DescriptorHeap`：固定大小（如 65536）的 combined image sampler 数组；纹理索引 24 位。
- 纹理槽分配/回收由渲染线程管理；删除延迟到帧完成（fence/timeline）。
- 渐变 LUT 使用独立图集（RGBA16F，512 宽）；实例携带偏移。
- 无 bindless 时：每批绑定一个有界描述符集（16–32 纹理），超出切批；功能一致，性能下降。
- 现状（S1.4 / S2.3）：每个帧槽持有两套描述符集——形状集（binding 0 实例缓冲）与字形集（binding 0 字形实例缓冲、binding 1 R8 图集数组、binding 2 RGBA8 图集数组）。图集各自的采样器固定为线性 + clamp-to-edge；纹理/LUT 的 bindless 堆随渐变 LUT 与图片落地。

### 5.5 当前实现范围（M1-S1.4 / S1.5 / S2.3）

S1.4 打通 `Shape` + `Brush` → GPU 绘制，CPU 侧 `buildScene()` 与 GPU 侧批次记录分离；S1.5 增加描边档位；S2.3 增加字形通道。

| 能力 | 已实现 | 待补齐 |
| --- | --- | --- |
| 场景 | `SceneSnapshot{clearColor, epoch, viewport, dpiScale, items, glyphs, atlasPages}`；`ShapeItem{shape, brush, transform, opacity, clip, paint, stroke, border}`；一个 item 就是一次绘制，填充 + 描边发布为两个 item；画家顺序即绘制顺序 | 图层、遮罩、脏区、动画通道、形状与文本交错 |
| 扁平化 | `src/render/scene_builder.cpp`：`describeShape` 折叠变换节点 → 视口剔除（描边时按半宽外扩）→ 画刷/形状/绘制模式分类 → 实例化，输出 `Instances + GlyphInstances + DrawBatches + SceneStats`；同时算出轮廓周长、多边形边长累计与切线原点供 dash 使用 | 路径/遮罩回退、几何缓存 |
| 形状 | Box（含圆角/平滑）、Ellipse、凸多边形（≤8 边）；布尔树与凹多边形计入 `dropped` | 布尔/凹多边形烘焙为路径 SDF 纹理 |
| 文本 | `GlyphItem{format, clip, glyphs}` → `GlyphInstance`（80 字节）；高度 ≤ 0 或完全出界的字形计入 `glyphsDropped`；图集页按 `id + version` 增量上传 | 富文本画刷（渐变文字）、装饰线、超采样与 mip |
| 画刷 | Solid、Linear、Radial（含焦点双圆心与 spread）、Image（源矩形 / Stretch / Tile / 九宫格 / UV 变换 / tint，按位图身份缓存纹理）；>4 停止重采样为 4 个；画刷自带变换未支持时降级为纯色 | Sweep、Blur、Acrylic、渐变 LUT、渐变画刷变换求逆 |
| 绘制模式 | Fill、Stroke（闭合轮廓上等宽带宽，可虚线）、Border（四边独立宽度 + 每边一色，内外轮廓相减，角部无缝隙） | 端点/连接几何、每边渐变、每边虚线、椭圆/多边形边框 |
| 合批 | 相邻同键项合并为一个实例化 draw（`BatchKey{kind, sdfKind, materialKind, paint, glyphFormat, imageSlot, scissor}`）；形状只有 scissor 变化或图像槽不同才切批，字形只有格式/裁剪变化才切批 | 图层/裁剪栈维度、bindless 下的格式合并 |
| 裁剪 | `ShapeItem::clip` / `GlyphItem::clip` → 像素对齐的 scissor；覆盖全目标的裁剪不切批；完全在目标外的项剔除 | 圆角/形状裁剪、最多 8 层裁剪栈、遮罩 |
| 管线 | 一个共享 pipeline layout + 每变体缓存的形状管线（三个特化常量同样传给顶点阶段，描边需要它外扩四边形）与字形管线（`GLYPH_FORMAT` 为唯一特化常量）；三角带 4 顶点/实例、动态 viewport/scissor、直通 alpha 混合 | 管线缓存序列化、异步编译、MSAA 路径 |
| 离屏 | `createOffscreenTarget()`/`encodeOffscreen()`/`readPixels()`（`R8G8B8A8_SRGB` + 回读缓冲），供 golden 测试使用 | 分辨率缩放、HDR、离屏层合成 |
| 诊断 | `SceneStats{submitted, drawn, dropped, clipped, glyphs, glyphsDropped}`；`validationErrorCount()` 供测试断言 | `FrameStats`、GPU 时间戳、批次直方图 |

---

## 6. SDF 求值与抗锯齿

### 6.1 解析 SDF

- Box/Ellipse/胶囊等在片元着色器中直接计算局部距离。
- 抗锯齿（`shaders/ui.hlsl` 的 `pixelCoverage()`）：覆盖率按像素方框对局部半平面求**精确面积积分**，而不是把覆盖率当成一维线性覆盖带。给定局部有符号距离 `d` 与屏幕空间梯度 `gradient = float2(ddx(d), ddy(d))`，把局部法向投影到像素正方形上：覆盖率是梯形分布，中段线性、两端为角部三角形：

```hlsl
float2 gradient = correctedCoverageGradient(inst, float2(ddx(d), ddy(d)), dpiScale);
float coverage = pixelCoverage(d, gradient);
```

- 距离在**局部空间**求值，导数取同一局部空间的屏幕导数；`pixel = length(gradient)` 仍用于描边宽度、阴影过渡与虚线弧长步长。`pixelCoverage()` 用归一化后的分量计算像素方框内的梯形分布，并通过实例变换恢复局部单位法向、对有限差分在尖角处高估的梯度幅值封顶（`correctedCoverageGradient`）。这样斜边不会因次像素相位不同出现周期性的表观线宽起伏，尖角像素也不会向外渗出覆盖率。
- 亮色背景上的深色前景另做感知补偿（`perceptualCoverage()`）：渲染目标带 sRGB 编码，而硬件混合在线性空间进行；直接把几何覆盖率当 alpha 会把半覆盖像素的显示亮度按伽马曲线抬亮，导致亮底斜线出现肉眼可见的粗细波动。按前景显示亮度推断对比背景，并用 sRGB 空间插值反推 alpha，使显示亮度重新与几何覆盖率一致；亮色前景在暗色背景上伽马压缩较弱，保持线性覆盖。
- 描边（`PAINT_KIND=Stroke`）在同一带宽公式上换成 `d = |sd| - w/2`；`StrokeScaling::NonScaling` 时半宽乘 `dpiScale * 一像素距离`，把 DIP 宽度换算成局部宽度，因此屏幕宽度不随形状缩放。
- 四边边框（`PAINT_KIND=Border`）先算外层 SDF，再用"逐边内缩的矩形 + 逐角收缩的半径"算内层 SDF，取 `max(sdOuter, -sdInner)`，按最近边（`qx > qy`）选边色。`brush` 带纯色填充时（UI 侧把同形状、紧邻的填充与边框合并为一条）在同一次片元里用外轮廓覆盖率、边框带面积与填充/边框透明度合成颜色与 alpha，外轮廓抗锯齿覆盖率只乘一次，圆角边缘不会因填充与边框各叠一次覆盖率而发白。
- 虚线用轮廓弧长 `s` 做 mask：像素对应的弧长步长取 `length(float2(ddx(s), ddy(s)))`，段两端各有一像素的软过渡；`offset` 只改实例数据。
- 四边形在顶点着色器按 `局部包围盒 + 2 设备像素（+ 描边半宽）` 外扩，保证过渡带不会被几何裁掉；外扩量按线性部分的最小列长换算到局部空间（保守）。
- 极细描边：`width = max(width, aa)`，并按比例降低 alpha（S1.5 未实现）。

### 6.2 路径 SDF 纹理

- 路径在 CPU 工作线程生成距离场，存入 R8 图集（4096²，LRU 分页）；默认策略见分册 02 §3.9。
- GPU compute 可用且路径大/动态/冷启动批量时，可改用 GPU 生成，输出同一编码与图集页；失败回退 CPU。
- 纹素编码：`value = clamp(sd / (2 * range) + 0.5, 0, 1)`，`range` 默认 2 DIP。采用线性编码而不是平方根编码：双线性过滤插值的就是有符号距离本身，直边在纹素之间不会出现周期性厚度抖动。
- 当前 CPU 烘焙按每个设备像素 2×2 纹素（受单边 512 纹素上限约束）：小尺寸图标里 1～2 像素宽的描边若只放一个纹素，双线性距离插值会把边缘糊成两像素过渡；2×2 超采样降低插值误差，边缘抗锯齿仍收在一像素内。
- 贴图实际跨度取 `ceil(cover / texel) * texel`，`sdfRect` 保存真实纹素网格跨度而不是取整前的包围盒；否则采样归一化会相对几何产生缩放或偏移，表现为直线厚度周期性波动。
- 片元：

```hlsl
float d = (texture(sdfAtlas, uv).a * 2.0 - 1.0) * range;
float2 gradient = correctedCoverageGradient(inst, float2(ddx(d), ddy(d)), dpiScale);
float coverage = pixelCoverage(d, gradient);
```

- 不使用纹理采样的 `fwidth` 直接求覆盖率：先用屏幕导数与实例变换修正梯度幅值，再交给与解析 SDF 相同的像素方框精确覆盖率公式，避免纹理采样与尖角处梯度误差造成边缘抖动。
- 纹理过滤：线性；边缘留至少 `range` 纹素的 padding（默认 16），避免距离场在边界被截断；不生成 mip（或使用保距 mip，见 8.3）。
- LOD：按屏幕缩放选择缓存桶（1.0、1.25、1.5625…）；放大超过阈值时后台重建更高分辨率。
- 超大路径：分块 SDF（1024² 页 + 1 纹素边界）或退化为解析基元组合。

### 6.3 字形

三种字形格式在 `GlyphFormat` 中固定（与 `shaders/text.hlsl` 的 `GLYPH_FORMAT` 一致），枚举值直接进实例的 `flags`：

| 格式 | 图集 | 用途 | 片元 |
| --- | --- | --- | --- |
| `Alpha8`(0) | R8 数组 | 原生字号灰度覆盖 | `coverage = sample` |
| `Distance`(1) | R8 数组 | 缩放/旋转/大字号 | 见下方距离覆盖公式 |
| `Color`(2) | RGBA8 数组 | 彩色字形（emoji） | `tint = texel.rgb, coverage = texel.a` |

`GlyphFormat` 的唯一来源是 `include/jewel/graphics/glyph_format.hpp`（图形模块，光栅化与渲染都消费它），`src/text/rasterizer.hpp` 与 `src/render/api/instance.hpp` 不再各留一份副本。三个枚举值（以及 `SdfKind`/`MaterialKind`）与着色器常量的一致性由 `instance.hpp` 的 `static_assert` 绑定，改常量不改枚举会编译失败。

- 灰度位图由 FreeType `FT_RENDER_MODE_NORMAL` 产出，子像素定位体现在实例位置上；命中测试用同一份 `geometryOf` 的 `bitmap_left/bitmap_top`。
- **距离场编码与符号约定**：`FT_RENDER_MODE_SDF` 输出 8 位值，128 是轮廓，`(value - 128) / 127 * spread` 得到以像素为单位的距离，**正值在字形内侧**（依据 `freetype.h` 对 `FT_RENDER_MODE_SDF` 的说明；`src/sdf/ftsdfcommon.c` 内部注释的约定相反，不能照抄）。`spread` 固定为 `kGlyphSdfSpread = 8`；渲染器给位图四周加 `spread` 像素 padding 并回填 `bitmap_left/top`，所以四边形本身已覆盖过渡带，顶点阶段不需要再外扩。
- coverage 用屏幕空间梯度归一化，缩放、旋转、非均匀缩放下过渡带都保持一像素：

```hlsl
float inside = (sample * 255.0 - 128.0) / 127.0 * 8.0;
float gradient = max(length(float2(ddx(inside), ddy(inside))), 1e-6);
float coverage = saturate(0.5 + inside / gradient);
```

- 文本与形状共用混合（直通 alpha）、scissor 裁剪与目标附件，但走独立管线与独立实例缓冲（见 4.2、5.1）。
- 彩色字形的 COLRv0 图层本轮不合成：请求 SDF 但只能拿到 CBDT/CBLC 位图时，光栅化器按**实际产出格式**回报 `RasterizedGlyph::format`，缓存按该格式建页，避免用距离管线采样彩色位图。

### 6.4 图像

- `ImageBrush` 直接采样纹理：压平期算出逐实例采样参数（源矩形、拉伸适配缩放、九宫格断点、平铺方式、UV 变换），片元着色器只做算术，因此同一笔结果可以缓存与单测。
- `Stretch`：`Fill` 直接把目标归一化坐标映射到图像；`None`/`Uniform`/`UniformToFill`/`Auto` 折算成 `s = 0.5 + (t - 0.5) / f`，图像只占据目标的一部分时由 `kImageFlagClipToSource` 让外部片元透明，而不是拉长边缘像素。`Auto` 在图像两轴均不超过目标时按 `None` 处理，否则按 `Uniform` 处理。
- `Tile`：`Tile` 取 `frac(s)`，`Mirror` 取三角波；平铺与 `Stretch::None` 组合时按图像原始尺寸重复。
- 九宫格：只在 `Stretch::Fill` 下生效，四角保持源像素尺寸，两条边与中心拉伸，实现为每轴一条分段线性映射。
- 位图按身份缓存（`Bitmap::hash()`，并保留位图本身用于碰撞校验），上传走一次性提交；纹理格式为 `R8G8B8A8_SRGB`，采样时硬件转线性，与其他实例字段的线性空间一致。
- 图像纹理是场景描述符集里的一段数组（binding 3，`kMaxImageSlots` = 64），共享一个采样器（binding 4）。本批采样哪一张由推送常量 `imageSlot` 决定：换图不改描述符、不换管线，只重推一次推送常量。槽位仍然留在 `BatchKey` 里（同一批的实例共用一个槽），因此不需要非一致描述的索引特性；槽位不同仍换批次，但代价从"绑描述符集 + 重绑管线"降到一次 4 字节推送。一帧最多 64 张图，超出按丢弃处理。

### 6.5 虚线描边

虚线不进入光栅化器的线段图元，而是转换为 SDF 覆盖：

1. **展开**：`Path::dashed` 按弧长把中心线切成 on 段子路径；偶数/奇数 pattern、offset、闭合 `adjustToPerimeter` 在 CPU 完成。
2. **描边转填充**：对每个 on 段应用 `StrokeStyle` 的 cap/join，生成填充轮廓。
3. **SDF 缓存**：结果路径进入路径 SDF 图集；缓存键包含 `(pathHash, width, cap, join, dashPattern, dashOffset, scaleBucket)`。
4. **快速路径**：圆角矩形/四边边框可在着色器内用轮廓弧长 `s` 计算 `dashMask(s)`，`dashOffset` 动画只更新 uniform，不重建几何。
5. **命中**：使用展开后的填充路径或弧长区间；不可见段不命中。
6. **限制**：单路径 dash 段数上限（如 100k）与每帧重建预算；超出时合并/降级为实线并告警。

四边独立边框默认每边独立排版；需要连续环绕时使用闭合轮廓的 `StrokeStyle`。SVG 的 `stroke-dasharray`/`stroke-dashoffset` 直接映射到 `DashStyle`。

描边转填充遇到相邻段方向反向（180° 折返）时没有有限的斜接交点：`Path::stroked` 对圆角连接在该顶点补半圆端帽，斜接/斜切退化为两侧法向端点，避免弧线切线与折返直线产生甩出视口的尖刺。

### 6.6 变换与 SDF

- 每个实例携带 2×3 世界变换；顶点着色器展开局部包围盒，片元插值得到局部坐标，SDF 仍在局部空间求值。
- 平移/缩放/旋转/斜切/镜像只更新实例矩阵，不重建几何或图集。
- 镜像（负行列式）：
  - 解析 SDF 按行列式符号翻转边法线/内外判定；
  - 路径 SDF 纹理在局部空间预生成，镜像由实例矩阵完成；
  - 文本字形整体镜像，布局/命中的逻辑顺序不变。
- 非均匀缩放：抗锯齿用变换后的局部单位/像素缩放（最大奇异值）；描边宽度按 `StrokeScaling` 决定是否随几何缩放。
- 嵌套变换在 CPU 合成为世界矩阵；命中测试用逆矩阵回到局部坐标。
- 旋转/斜切裁剪使用 SDF clip，不使用 scissor；裁剪形状与内容共享同一变换。
- 图层/模糊/阴影默认在屏幕空间应用；局部效果模式可随几何缩放（由效果参数指定）。
- 渲染变换动画只更新实例矩阵；布局变换动画在 UI 线程采样并重新布局。
- 透视/3D 变换只作用于合成层，不进入 2D SDF 求值。

#### 6.6.1 当前实现范围（着色成本）

4K、200 张卡片（≈6.9 Mpx）的实测把一帧的成本拆成三块：清屏 + 上传 + 提交等待
360–390 µs，着色 700–800 µs，绘制调用 < 2 µs（见 §10.3）。着色是大头，因此逐实例
不变的部分一律搬到顶点着色器：

- **圆角半径夹取**（`clampRadii`）只依赖实例：四个除法原来每像素做一遍，现在算一次、
  按 `nointerpolation` 传给片元着色器。A/B 实测 4K/200 卡：1125–1173 µs → 804–862 µs
  （中位数 −17%），圆角平滑的额外成本从 +26 µs 降到 ±2 µs。
- 片元着色器里剩下的每像素除法只有抗锯齿覆盖带的一处；抗锯齿宽度由 `ddx/ddy` 现算，
  不能搬到顶点着色器（非均匀缩放下四角的方向不同）。
- 再往下压要靠减少写出的字节（过度绘制、目标格式），而不是着色器指令：一次 4K 全屏
  着色按 4 B/像素写回就是 33 MB，已经接近这块卡的带宽预算。增量重绘只在脏区内写着色，
  正是这条约束下的正确做法。

---

## 7. 裁剪、图层与合成

### 7.1 裁剪

| 裁剪类型 | 实现 | 成本 |
| --- | --- | --- |
| 轴对齐矩形 | scissor | 最低，但会切批 |
| 圆角矩形/椭圆/圆/胶囊/多边形 | 片元 SDF | 低，不切批 |
| 任意路径/布尔 `GroupShape` | 路径 SDF 纹理裁剪，或烘焙为遮罩 | 低到中 |
| 多层/超过 8 个裁剪 | R8 遮罩纹理 / stencil | 中；可能切批 |
| 图层裁剪（透明度/模糊） | 离屏附件 + 合成 | 高，仅必要时 |

- `Clip` 栈按交集组合；`ClipRule::Exclude` 对单条裁剪取反，可用于镂空。
- 裁剪形状随实例携带 `ClipState` 索引；scissor 仍使用保守 AABB 快速排除。
- SDF 裁剪 coverage 与内容 coverage 相乘一次；mask 使用 8-bit coverage，不再做二值 stencil 边缘，避免重复抗锯齿。
- 裁剪形状与内容共享世界变换；路径 SDF 在局部空间生成，裁剪动画只更新矩阵/参数。
- 布尔结果按 `(shapeHash, fillRule, scaleBucket)` 缓存；大表达式树或路径操作先烘焙，避免逐像素遍历。
- 图层内的裁剪在离屏渲染时应用，再按图层 opacity/blur 合成。
- `ClipState` 是每帧构建的紧凑记录，实例只保存索引；每条 record 包含 `Analytic/PathSdf/Mask` 类型、`ClipRule`、2×3 变换、路径 SDF 纹理索引、fill rule 与 AA 标志。

### 7.2 图层

```text
LayerBegin(opacity, blurRadius, clip, mask)
   ... children ...
LayerEnd()
```

- 图层渲染到离屏纹理（`R16G16B16A16_SFLOAT`），再按 opacity/blur 合成。
- 图层内容未变化且无动画时，复用上一帧纹理（缓存键：内容版本 + 尺寸 + DPI）。
- 图层嵌套深度上限 8；超出合并或降级。
- 图层是亚克力/模糊/遮罩的载体。

### 7.3 背景效果（模糊 / 亚克力）

```text
当前颜色附件
   │ 1. 捕获目标区域（copy / local read）
   ▼
BackdropTexture（区域）
   │ 2. 降采样金字塔（1/2, 1/4, 1/8）
   │ 3. 双 Kawase / 高斯近似 上采样
   ▼
BlurredBackdrop
   │ 4. 混色（tint）、明度/饱和度修正
   │ 5. 单像素噪点（设备像素）
   ▼
Acrylic 输出
```

- 优先 `VK_KHR_dynamic_rendering_local_read` 直接读取当前附件；否则先 `vkCmdCopyImageToBuffer/Image` 捕获区域，ping-pong 附件。
- 模糊半径映射到金字塔层数；半径越大层数越多；质量档位（低/中/高）控制迭代次数。
- 噪点：每个设备像素取一个哈希值（`noiseScale` 是噪点纹素覆盖的像素数），在 **gamma
  空间**等幅叠加、强度由 `noiseOpacity` 控制。柔和靠的是低振幅（默认强度下标准差约一两个
  灰阶）而不是跨像素平滑：任何让相邻像素共享权重的做法（帐篷核、双线性插值）都会把颗粒
  糊成两像素的斑块，看起来又粗又像脏抹布。线性空间直接加减同样不行——暗部的 sRGB 差值会
  被放大数倍，变成大块脏色。
- 静态背景缓存：若背景脏区未与亚克力区域相交，复用上一帧模糊结果；滚动/动画时按脏区部分更新。
- 系统级 Mica/Acrylic（Win11 22H2+）优先用 DWM 属性，减少 GPU 成本（见分册 06）；Win10 的 `WindowBackdrop` 回退 `None`，内容如需模糊需显式使用 `AcrylicBrush`/`BlurBrush`。
- 阴影：对 SDF 形状外扩后做高斯模糊；elevation token 控制模糊半径、偏移与透明度；阴影可缓存为离屏层，内容平移时仅平移。
- 交互反馈：控件在自己的 `paint()` 里叠加半透明画刷，动画只改变 opacity/颜色；不重建几何。
  框架不提供"状态层"通用物，也不在渲染层存任何控件动画数据。
- 帧循环：UI 线程只构建场景并**异步提交**，不等待编码/呈现；渲染线程呈现完一帧后回头请求
  下一帧（`IWindow::requestFrame()`），还有动画才继续产帧。节拍由交换链 FIFO 的 present 阻塞到
  vblank 决定，平台侧没有写死的刷新率。唯一的定时器是缩放节流用的一次性 settle 计时器
  （见分册 05 §8.4），它只决定"什么时候可以做下一次布局"，不决定出帧节拍。
- 帧请求必须**跨线程原子合并**：`requestFrame()` 会被 UI 线程与渲染线程同时调用，实现要
  `先置位再投递`、由消息处理函数清位；顺序反了会让标记卡在"已排队"，泵因此永久停摆。
- 场景里的 `AnimationChannelTable` 仍为空：逐条目的合成属性动画属于 M6-S6.5，尚未接管任何属性。
- 涟漪：SDF 圆形裁剪 + 缩放/透明度动画，作为设计语言的可选模板效果（MD3 默认不使用涟漪）。

#### 7.2.1 当前实现范围（M5-S6.4 第二步：场景侧的图层跨度）

- `buildScene()` 把每个 `SceneLayer` 的条目区间换算成**实例区间**：组内可能有被丢弃的
  条目（被裁剪、画刷无效），因此实例区间与条目区间不相等，`BuiltScene::layers` 记录
  `firstInstance`/`instanceCount`/`depth`/`opacity`/`blurRadius`。
- `BatchKey` 增加 `layer` 字段：图层边界必然切断批次，否则同一个批次会跨越合成组，离屏
  渲染无从下手。这样合批的其余规则（键相同即合并）保持不变，画面结果逐像素不变。
- 渲染侧已实现**嵌套组**的离屏合成：`layer.cpp` 按 (飞行帧槽, 嵌套深度) 缓存全尺寸
  `R8G8B8A8_SRGB` 颜色附件，把组内实例区间渲染进去（透明清屏），再以
  `shaders/effects.hlsl` 的全屏三角形按 `opacity` 盖回父目标；父目标在合成前结束渲染
  作用域、合成后用 `loadOp = LOAD` 重新打开，像素因此不会丢失。子组在父组的纹理还没
  结束时就递归合成进来，所以任意深度都按同一套顺序执行。
- UI 侧同步调整：组的不透明度不再折进条目，统一由合成遍应用（只有超出深度/数量上限、
  被拒绝的组才用 `foldedOpacity` 折进条目）。这样单个组的淡化只发生一次。
- 合成管线按目标格式缓存，描述符按 (飞行帧槽, 图层序号) 分配：同一个命令缓冲里被引用过
  的描述符集不能再写，所以不能像纹理那样按深度复用。上限：嵌套深度 8 层
  （`kMaxComposeLayers`，同时存在的离屏纹理数）、每帧 64 个组（`kMaxFrameLayers`），
  超出的组按条目淡化。
- `blurRadius`（组自身内容）走两遍可分离高斯：先渲染到图层纹理，`PSBlur` 在它与一张
  中间纹理之间来回，σ 取半径本身、核支撑到 3σ（最多 24 个采样点），输出保持预乘 alpha。
- 裁剪形状参与合成遮罩：`SceneLayer::clipShape` 由场景构建器解析成
  `ClipMaskKind::Box`（四角半径）/`Ellipse`（解析距离场）或 `Sdf`（`pathSdfFor()` 烘焙
  的路径距离场贴图，覆盖任意路径与布尔结果）。`effects.hlsl` 的 `MaskCoverage()` 在合成
  时把覆盖率乘进整组，模糊因此不会溢出被裁剪的形状；`Sdf` 遮罩复用场景的图像槽位。
- 尚未实现：静态背景模糊缓存、降采样金字塔、脏区捕获。
- 字形（`SceneSnapshot::glyphs`）始终绘制在形状之后，不参与图层：它们的实例在自己的
  下标空间里，只由顶层内容的收尾调用整批绘制一次。

#### 7.2.2 当前实现范围（增量压平：按不可变块复用）

- 场景条目由不可变块拼成（`BlockList`），块指针就是内容身份：同一块在两帧里出现，内容
  一定逐字节相同。`SceneFlattenCache` 因此把**每个冻结块的压平结果**缓存起来——实例、
  批次、局部图像槽、图层包围盒与逐条目实例起点——下一帧遇到同一个块只把实例整块搬过去，
  跳过逐条目的形状解析、剔除、SDF 烘焙与渐变重采样。
- 可缓存的块必须与周围场景无关。拼接时校验三件事：DPI 与视口、条目归属图层的游程
  （游程逐项相同，块内条目的 `BatchKey::layer` 才仍然有效）、图层父链（图层包围盒的
  祖先累计依赖它）。任一不符就丢掉该块的缓存并就地重压。
- 图像槽是全局序号：拼接时按块顺序把块内局部槽登记到整帧表，批次键里的 `imageSlot`
  只改这一个字段（实例数据里不存槽位）。整帧槽位超过 `kMaxImageSlots` 时整体退回一次
  全量压平，结果与不缓存时逐字节相同。
- 可变尾部（这一帧新录的条目）永远就地压平，并与前一块的末批次合并；缓存只在条目数
  达到 `kFlattenCacheMinItems`（1024）时启用，小场景逐帧全量压平本来只要几十微秒。
- 拼接的成本只剩实例缓冲的一次整块拷贝：实测（release）8000 条目全量 3.0–3.6 ms、
  块全命中 0.66–0.71 ms。要再往下压，得让实例上传也按块进行，而不是先拼成一整块。
- 正确性以“缓存输出与 `buildScene()` 逐字节相同”为准（`[flattencache]`）：首帧、稳态帧、
  只改一块、只改尾部、改视口、跨块图层。

#### 7.3.1 当前实现范围（M5-S6.4 第一步：SDF 阴影）

- 阴影是一次普通绘制遍：`ShapePaint::Shadow` 用形状自己的距离场生成覆盖率——剪影内部
  为 1，外侧按 `(1 - d / r)²` 衰减，`r` 是 `ShadowStyle::blurRadius`（场景 DIP）换算成的
  设备像素。成本与半径无关，也不需要额外的离屏纹理或高斯模糊，这正是 §7.3 里“避免
  高斯模糊”的做法。
- 片元着色器同时求**两个**距离场：实例平移已含偏移，因此 `sd` 是平移后剪影的距离，负责
  衰减；控件自身的距离要把坐标搬回控件（`p + M⁻¹·offset`）再求，只用来裁掉轮廓以内
  的部分。轮廓以内不挖空剪影——否则阴影会退化成一个随偏移平移的空心环，而且半透明填充
  会把阴影透在下面（见 `shadow.cpp` 的“实心落影”与“半透明填充”用例）。
- 四边形由顶点着色器按 `blur / minScale` 向外扩张；偏移直接叠加到实例的场景空间平移
  上，因此阴影与形状一起旋转、缩放。阴影颜色走普通纯色材质路径，图层不透明度与其他
  条目一致。
- 覆盖盒形、椭圆、凸多边形与任意路径（烘焙 SDF 贴图）四种距离场。逐边边框不支持阴影。

#### 7.3.2 当前实现范围（M5-S6.4 第三步：模糊画刷与亚克力）

- `BlurBrush`/`AcrylicBrush` 在 UI 场景构建器里编译成**一个背景模糊组**：
  `SceneLayer::backdropBlurRadius` 来自画刷，`clip`/`clipShape` 取形状自身，因此组正好
  覆盖画刷的形状。纯 `BlurBrush` 组没有自己的条目；`AcrylicBrush` 在组内多画一条 tint
  形状（`SolidBrush{tint}`），噪点按 `noiseOpacity` 在合成时叠加。
- 渲染侧 `compositeLayer()`：
  1. 结束父目标渲染作用域，`captureBackdrop()` 用 `vkCmdCopyImage` 把父目标的**组区域**
     （外扩 3σ 的模糊支撑）拷进图层的背景纹理（交换链与图层纹理因此声明
     `TRANSFER_SRC` 用途）；两张图像同格式、同尺寸，布局在拷贝前后显式转换。
  2. `blurTexture()` 先在**半分辨率**上做一遍降采样（双线性采样自带预滤波），再在半分辨率
     纹理之间跑两遍可分离高斯（σ 折半、核支撑按半分辨率像素计）；结果由合成遍用双线性
     放大，填充面积降到四分之一，实测与全分辨率高斯的面板区域逐通道差 0.23 灰阶。
     三遍都按同一矩形裁剪，只填充需要的那块。
  3. 重新打开图层纹理：先铺满模糊后的背景，再画组内条目（亚克力 tint）。
  4. `resumeColorTarget()` 后按 `opacity` + `MaskCoverage()` 合成回父目标，
     `scissor` 取组裁剪矩形，圆角/路径遮罩由着色器完成。
- 背景模糊组放在嵌套组里时，捕获的是**父组纹理**（也就是同组内已经画过的内容），因此
  组内玻璃只能模糊同一组里的东西；这条语义在 `golden.effects` 的"嵌套组内模糊"用例里
  有像素断言。图层纹理因此也声明了 `TRANSFER_SRC`。
- 亚克力的 `luminosity`/`saturation` 在第 3 步铺背景时应用（`PSComposePremultiplied`）：
  先把预乘颜色还原成直通色，在 gamma 空间按 `dot(色, 0.2126/0.7152/0.0722)` 求亮度后
  插值——`saturation 0` 完全去饱和、`luminosity > 0` 向白色插值、`< 0` 向黑色插值。tint
  随后作为组内纯色形状叠在上面，所以色调不会被背景修正影响。
- `EdgeMode` 映射到三个采样器（`Clamp`/`Mirror`/`Wrap`），按图层写入它自己的描述符集，
  模糊遍与背景铺底都用同一个采样器；影响的是模糊核在窗口边缘越界采样时的行为。
- 背景捕获不再是整幅拷贝：`compositeLayer()` 先算出组的合成范围（裁剪矩形，或包围盒外扩
  模糊支撑）在设备像素下的矩形，捕获时把它再外扩 3σ 并按 `VkImageCopy` 的子矩形拷贝，
  两遍模糊与铺底也都被 `vkCmdSetScissor` 限制在同一块区域——模糊核需要的那点区域外源像素
  已经包含在内。组外的像素不参与填充，代价随画刷面积而不是窗口面积增长。
- 简化与后续：仍缺脏区判定（每帧都会重拷同一块区域）与静态背景缓存。

### 7.4 混合与色彩

- 预乘 Alpha：`src + dst * (1 - src.a)`。
- 文本/形状/图像统一预乘；避免 sRGB 空间混合误差。
- 图层合成在线性空间；最终由 swapchain sRGB 编码。
- HDR：合成目标 `R16G16B16A16_SFLOAT`，色调映射可选。

---

## 8. 资源与内存

### 8.1 分配器

- 内部封装 VMA（或等价实现）：线性/桶分配、专用分配、延迟释放。
- 预算：`VK_EXT_memory_budget` 可用时读取；否则按堆大小 70% 估算。
- 超预算时按优先级驱逐：路径 SDF 缓存 → 图片缓存 → 字形图集页 → 图层缓存。

### 8.2 上传

- 每帧 staging ring（默认 32 MB）；批量 `vkCmdCopyBufferToImage`。
- 纹理上传在传输队列；时间线信号量同步到图形队列。
- 字形/路径 SDF 默认在 CPU 工作线程生成后进入上传队列；GPU SDF 可选路径直接写图集；同帧内合并。
- 大图使用专用暂存缓冲，避免挤占 ring。

### 8.3 图集

| 图集 | 格式 | 默认大小 | 淘汰 |
| --- | --- | --- | --- |
| 字形覆盖 | R8 | 1024² × 2 页（渲染侧可占纹理数组 1–4 层） | 整页 LRU（按 `lastUsedFrame`） |
| 字形 SDF | R8 | 1024² × 2 页 | 整页 LRU |
| 彩色字形 | RGBA8 | 1024² × 2 页 | 整页 LRU |
| 路径 SDF | R8 | 4096² | LRU + LOD |
| 小图 | RGBA8/sRGB | 4096² | LRU |
| 渐变 LUT | RGBA16F | 512×512 | 环形复用 |

S2.3 实现的字形图集（`src/text/glyph_atlas.*`、`glyph_cache.*`）：

- 每种格式一个 `GlyphAtlas`，页为方图，默认 1024²、上限 2 页；页已满时按 `lastUsedFrame` 让出最久未用的一整页（`recycle` 清空但保持 `version` 单调递增，渲染侧因此会重传）。
- 页内用 shelf（货架）分配器，字形间留 1 像素间隔，线性采样不会沾到邻居覆盖。
- **页 id 进程内唯一**（原子递增）：渲染侧按 `id` 缓存已上传内容，两个缓存实例若撞 id，第二个场景会采样到第一个的字形。`AtlasPageSnapshot.id + version` 决定是否需要重传，静态帧只付一次指针拷贝。
- 上传走独立的 one-shot 命令缓冲（`text_atlas.cpp`）并等待完成，避免 staging 内存跨帧存活。
- 渲染侧的纹理数组固定 4 层（`kMaxAtlasLayers`），R8 与 RGBA8 各一个数组；`GlyphQuad::layer` 选层，越界的字形被后端静默丢弃。
- 图集分配使用 Skyline/MaxRects；碎片率 > 30% 时整理/重建。
- 图集页切换通过 bindless 索引，不产生额外 draw；当前用纹理数组层号达到同样效果。
- 图集页切换通过 bindless 索引，不产生额外 draw。

---

## 9. 管线与着色器编译

- 着色器源码在 `shaders/`，离线编译为 SPIR-V 并嵌入二进制；运行时不依赖编译器。
- 管线缓存持久化到用户目录；版本号包含驱动/设备/着色器哈希。
- 异步编译：首次出现的变体在渲染工作线程创建，主线程使用占位纯色管线；完成后替换。
- `VK_EXT_pipeline_creation_cache_control` 可用时避免阻塞。
- 管线数量监控；超过阈值告警（通常意味着变体键设计有问题）。

---

## 10. 多线程录制

### 10.1 录制模型

```text
主渲染线程：
  构建批次列表（顺序确定）
  按批次组切分为 K 个 chunk
  分发给 K 个录制工作线程
  每个 worker：自己的 VkCommandPool + 次级命令缓冲
  worker 完成后，主线程按顺序 vkCmdExecuteCommands
  主线程提交 queue
```

- 次级缓冲不继承状态：render pass 使用 `VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT`；动态渲染使用 `VK_COMMAND_BUFFER_USAGE_RENDERING_CONTINUE_BIT` + `VkCommandBufferInheritanceRenderingInfo`；
- 每个 chunk 内部状态自包含（管线、描述符、推送常量）；
- 层与层之间串行；同层内不同批次可并行录制；
- 障碍与布局转换由主线程在 chunk 边界统一插入。

### 10.2 线程安全

- `VkCommandPool` 每线程独立；禁止跨线程复用。
- 描述符写入在录制前完成；录制期间只读。
- 实例/uniform 缓冲按 chunk 预分配切片，避免原子写。
- 上传与录制可重叠：上传在传输队列，录制在图形队列，信号量汇合。

### 10.3 性能目标

- 4 工作线程下，录制时间随批次数近线性下降；
- 单帧批次数 < 200 时，录制开销 < 1.5 ms；
- 批次构建无堆分配（使用帧内 arena）。

---

## 11. 呈现、同步与帧调度

- 每帧一个时间线信号量值；CPU 等待 `frame - framesInFlight`。
- swapchain 图像获取/呈现使用二值信号量 + 队列族所有权转移（如需要）。
- 窗口 resize：视口更新立即生效；布局结果可能晚到。布局未提交时按 `viewport / layoutSize` 生成临时 `resizeTransform`，旧场景缩放/平移到新视口。
- `resizeTransform` 与 UI 命中测试共用；布局提交后 `layoutSize == viewport.size`，变换恢复 identity。
- swapchain 重建最多每帧一次；未完成时跳过该帧呈现，不阻塞 UI/布局线程。
- `VK_KHR_present_wait` 可用时精确控制延迟；否则按 FIFO 估算。
- 设备丢失：停止提交、销毁资源、重建设备与所有图集/管线；UI 快照重放。
- 窗口最小化：暂停该窗口的 swapchain 与渲染，保留最后一帧。
- 多窗口：同一设备与队列；每窗口独立 swapchain；渲染线程轮转提交，按脏区/动画决定是否重绘。

---

## 12. 诊断与降级

### 12.1 统计

- CPU：合批耗时、录制耗时、上传字节、提交耗时。
- GPU：每 pass 时间戳（若支持）；总帧时间。
- 计数：draw call、实例数、图集占用、缓存命中率、管线切换次数。
- 输出到 `FrameStats`，可由应用读取或叠加显示。

### 12.2 调试

- `VK_EXT_debug_utils` 标记：`Frame`、`Layer`、`Batch`、`Blur`。
- 批次可视化：按批次随机着色（调试模式）。
- 过度绘制可视化：统计每像素绘制次数（可选 pass）。
- RenderDoc/PIX 捕获标记。

### 12.3 降级策略

| 场景 | 降级 |
| --- | --- |
| 无 bindless | 有界描述符集，切批 |
| 无动态渲染 | render pass |
| 无独立传输队列 | 图形队列拷贝 |
| 无本地读取 | 背景拷贝 + ping-pong |
| 显存不足 | 降低图集/缓存，关闭背景模糊缓存 |
| 驱动异常 | 禁用增强特性，重启设备 |

---

## 13. 验证标准

- [ ] Debug 构建在验证层下运行 72 小时压力测试零错误。
- [ ] 4K@120Hz 目标场景达到第 7 节预算（见总览）。
- [ ] 静态界面 draw call ≤ 32；复杂界面 ≤ 64。
- [ ] 亚克力区域在滚动时背景正确更新，静止时缓存命中率 > 90%。
- [ ] 10,000 字形单帧合批 ≤ 2 draw。
- [ ] 平移/拉伸/旋转/斜切/镜像后 SDF 覆盖、描边与命中一致；镜像不产生绕数错误。
- [ ] 非均匀缩放下 `ScaleWithShape`/`NonScaling` 描边与虚线宽度正确。
- [ ] 嵌套变换、旋转/任意 Shape 裁剪、变换动画无重排/重绘。
- [ ] 矩形/圆角矩形/圆/椭圆/路径/布尔结果裁剪的视觉、AA 与命中一致；超过 8 层裁剪的 mask 回退正确。
- [ ] 窗口缩放/最小化/恢复/DPI 切换无泄漏、无花屏；viewport 先更新、布局异步不阻塞 UI。
- [ ] 设备丢失模拟（`VK_ERROR_DEVICE_LOST`）后 1 帧内恢复。
- [ ] 无 bindless 的 Baseline 设备功能完整（允许性能下降）。
- [ ] 管线缓存冷启动与热启动帧时间差 < 20%。
