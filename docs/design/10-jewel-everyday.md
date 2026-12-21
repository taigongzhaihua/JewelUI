# Jewel Everyday 默认外观设计规范

| 项目 | 内容 |
| --- | --- |
| 状态 | 已实现：`everyday` 设计包作为默认外观，`md3` 作为备选保留 |
| 面向版本 | JewelUI，基于提交 `7dc98c1` 的控件与主题接口 |
| 设计包标识 | `everyday`；编译期选择 |
| 默认外观 | 默认 `everyday`；保留 `md3` 显式选择（`-DJEWEL_DESIGN=md3`） |
| 参考样机 | 本次会话制作的 `jewel-everyday-gallery.html`，为视觉示意，不是渲染规范或最终实现 |
| 数值单位 | 几何、字号、行高均为 DIP；时间为毫秒；颜色为 sRGB |

本文规定一个供日常 Windows 桌面应用使用的独立设计包。它借鉴样机的柔和中性色、小圆角、清晰分组与适中密度，不复制特定操作系统的设计语言。样机中浏览器原生控件、简化图标及静态状态不作为像素级参考；本文与样机不一致时以本文为准。

**范围**：描述设计令牌、控件度量、状态、过渡、variant、与现有架构的衔接及验收。当前实现覆盖 `everyday` 设计包、独立视觉实现目标、CMake 默认选择与专项测试；系统对比度主题同步、系统减少动效偏好接入及 Windows 实机视觉验收仍按 §8/§10 单独核查。

## 1. 原则与约定

1. **内容优先**：默认平面，主要通过表面颜色、细边框和间距分组，阴影只用于浮层。
2. **桌面友好**：32 DIP 是通常的最小控件高度，不是固定高度；文字缩放或内容增大时允许扩展。
3. **有限强调**：常规操作中性，强调色用于主操作、选择、焦点和进度。危险操作使用错误色。
4. **状态可组合且连续**：选择状态、指针状态和键盘焦点分别计算，状态视觉默认平滑过渡；不依靠颜色作为选择或错误的唯一依据。
5. **与行为分离**：外观只表达控件实际提供的状态，不增加选择、关闭、验证、导航等行为。
6. **独立 variant**：名称与 MD3 无兼容义务；使用者按编译选定的设计包编写名称。空字符串代表本包默认样式，未知名称回退到该控件默认样式；调试构建宜输出诊断，不能改变控件行为。
7. **样式覆盖**：经 `VisualHost` 提供的显式背景、前景、边框、圆角、阴影、字体覆盖遵从框架合并规则；状态处理不得绕过用户覆盖。

## 2. 全局设计令牌

### 2.1 度量

| 令牌 | 值 | 用途 |
| --- | ---: | --- |
| `height.small` / `default` / `large` | 28 / 32 / 40 | 小、常规、大型操作的最小高度 |
| `icon.small` / `default` / `large` | 14 / 16 / 20 | 常用图标边长 |
| `space.1` / `.2` / `.3` / `.4` / `.5` / `.6` / `.8` | 4 / 8 / 12 / 16 / 20 / 24 / 32 | 间距与内边距 |
| `stroke` | 1 | 默认边框 |
| `focus.width` / `focus.gap` | 2 / 2 | 焦点指示宽度、外扩间距 |
| `row.standard` / `row.double` / `row.compact` | 36 / 56 / 28 | 列表项最小高度 |
| `hit.min` | 28 × 28 | 小型指针操作的推荐最小命中区域；更大区域优先 |

形状梯度对应 `ShapeTokens`：`None=0`、`ExtraSmall=4`、`Small=6`、`Medium=8`、`Large=10`、`ExtraLarge=12`、`Full=短边×0.5`。普通按钮使用 `Small`，卡片及菜单使用 `Medium`，对话框使用 `ExtraLarge`；只有开关轨道、圆点等真正圆形或胶囊形的元素用 `Full`。尺寸不足时将半径限制在几何允许范围内。

### 2.2 字体

字体采用现有系统 UI 字体与有序回退链，不捆绑字体；字重数字表示目标字重，按可用字重回退。`TypeStyle.lineHeight` 为**行高与字号之比**，不是 DIP 值。下表完整覆盖现有 15 个 `TypeScale`；字间距默认为 0 DIP。

| TypeScale | 字号 / 行高 | 字重 |
| --- | --- | ---: |
| DisplayLarge | 40 / 48 | 600 |
| DisplayMedium | 36 / 44 | 600 |
| DisplaySmall | 32 / 40 | 600 |
| HeadlineLarge | 28 / 36 | 600 |
| HeadlineMedium | 24 / 32 | 600 |
| HeadlineSmall | 20 / 28 | 600 |
| TitleLarge | 18 / 26 | 600 |
| TitleMedium | 16 / 24 | 600 |
| TitleSmall | 14 / 20 | 600 |
| BodyLarge | 16 / 24 | 400 |
| BodyMedium | 14 / 20 | 400 |
| BodySmall | 12 / 18 | 400 |
| LabelLarge | 14 / 20 | 500 |
| LabelMedium | 12 / 18 | 500 |
| LabelSmall | 11 / 14 | 600 |

### 2.3 完整颜色角色

下表为 `ColorScheme` 的全部 34 个角色。`HC` 是本包固定高对比度**基线**，不是对 Windows 系统对比度主题颜色同步的承诺。颜色均不透明；`Shadow`、`Scrim` 的透明度在绘制时单独乘入。HC 不依赖微弱状态层或阴影表达边界，系统对比度主题集成见 §8。

| `ColorRole` | 浅色 | 深色 | HC 基线 |
| --- | --- | --- | --- |
| Primary | `#456F67` | `#85B8A9` | `#FFFF00` |
| OnPrimary | `#FFFFFF` | `#132C25` | `#000000` |
| PrimaryContainer | `#DCEBE6` | `#344D46` | `#FFFF00` |
| OnPrimaryContainer | `#35675D` | `#B7DDD0` | `#000000` |
| Secondary | `#526C65` | `#AECABF` | `#FFFFFF` |
| OnSecondary | `#FFFFFF` | `#1B332C` | `#000000` |
| SecondaryContainer | `#DEEAE5` | `#354B43` | `#FFFFFF` |
| OnSecondaryContainer | `#314D42` | `#C2DED2` | `#000000` |
| Tertiary | `#59667A` | `#BAC8DF` | `#00FFFF` |
| OnTertiary | `#FFFFFF` | `#1D2D40` | `#000000` |
| TertiaryContainer | `#E2E9F4` | `#354458` | `#00FFFF` |
| OnTertiaryContainer | `#34445A` | `#D4E1F7` | `#000000` |
| Surface | `#FAFBFC` | `#252C30` | `#000000` |
| OnSurface | `#252B31` | `#EDF2F0` | `#FFFFFF` |
| SurfaceVariant | `#F0F2F4` | `#20272B` | `#000000` |
| OnSurfaceVariant | `#5E6A71` | `#AEBDB8` | `#FFFFFF` |
| SurfaceDim | `#E8EDEE` | `#1C2225` | `#000000` |
| SurfaceBright | `#FFFFFF` | `#354044` | `#000000` |
| SurfaceContainerLowest | `#FFFFFF` | `#30383C` | `#000000` |
| SurfaceContainerLow | `#F7F8F9` | `#293135` | `#000000` |
| SurfaceContainer | `#F0F2F4` | `#30383C` | `#000000` |
| SurfaceContainerHigh | `#EDF1F1` | `#354044` | `#000000` |
| SurfaceContainerHighest | `#E5EBE9` | `#3B484B` | `#000000` |
| Outline | `#71807E` | `#82918C` | `#FFFFFF` |
| OutlineVariant | `#E3E7EA` | `#3A4549` | `#FFFFFF` |
| Error | `#B44747` | `#FFB4AB` | `#FF8080` |
| OnError | `#FFFFFF` | `#5C1111` | `#000000` |
| ErrorContainer | `#FBE7E5` | `#5B3030` | `#FF8080` |
| OnErrorContainer | `#812B2B` | `#FFDAD6` | `#000000` |
| Shadow | `#000000` | `#000000` | `#000000` |
| Scrim | `#000000` | `#000000` | `#000000` |
| InverseSurface | `#293439` | `#DCE6E1` | `#FFFFFF` |
| InverseOnSurface | `#F1F5F3` | `#23302A` | `#000000` |
| InversePrimary | `#B7DDD0` | `#35675D` | `#000000` |

**表面用法**：页面 `Surface`；侧栏 `SurfaceVariant`；卡片和输入背景 `SurfaceContainerLowest`；次级表面 `SurfaceContainerLow`；弹层浅色用 `SurfaceContainerLowest`、深色用 `SurfaceBright`。主文字 `OnSurface`，说明 `OnSurfaceVariant`，强调按钮 `Primary` / `OnPrimary`，选中项 `PrimaryContainer` / `OnPrimaryContainer`，必需边界 `Outline`，装饰分隔 `OutlineVariant`。

样机的浅色弱边框 `#E3E7EA` 保留给装饰；为满足输入框边界辨识，本文将 `Outline` 调整为 `#71807E`。默认强调色即各模式的 `Primary`；使用 `Theme::withAccent` 之后必须验证实际生成的前景、容器和状态色，不能假设任意强调色都满足对比度。

**禁用色**：浅色文字 `#929C9F`、深色文字 `#778580`；背景用 `SurfaceContainerLow`、边框用 `OutlineVariant`。HC 使用 `#A6A6A6` 文字及边界，并保留勾选、滑块位置等形状信息。禁用态不响应指针和焦点；不通过对整个控件统一降透明度实现。

### 2.4 高度、阴影与材质

| 用途 | 阴影颜色及 alpha | 模糊半径 | 偏移 Y |
| --- | --- | ---: | ---: |
| 常规控件、平面卡片 | 无 | 0 | 0 |
| 轻浮起卡片、FAB | 黑色 0.10 | 8 | 2 |
| Tooltip | 黑色 0.15 | 8 | 2 |
| 菜单、Snackbar | 黑色 0.18 | 16 | 6 |
| Dialog | 黑色 0.22 | 24 | 8 |

深色模式可提高黑色 alpha 至上述值的 1.4 倍，最大 0.35；HC 关闭阴影并使用实线边界。各 `ElevationLevel` 应明确映射这些用途，避免用阴影表达唯一边界。默认 `SurfaceMaterials` 为实色，`defaultBackdrop=None`；不依赖 Mica/Acrylic。

## 3. 状态合成与过渡

### 3.1 状态解析

每帧按以下次序确定结果；没有相应状态的控件忽略该层：

1. 基础 variant 和显式属性决定形状、表面与内容色。
2. checked、selected、indeterminate 或 expanded 决定持久状态；组合态保留可辨认标记。
3. 禁用时替换为禁用调色板，不响应 hover、pressed；否则临时状态取 `Pressed > Hover > Rest`。
4. 输入错误改变边框及说明；聚焦仍独立显示。错误和焦点并存时，内侧错误边框加外侧焦点环。
5. `FocusVisible` 最后绘制，不被 hover、选择或错误覆盖；输入框有焦点时也显示焦点边框。

**中性状态层**：浅色 hover/pressed 叠加 `OnSurface` 的 0.04/0.08；深色为 0.06/0.12。状态层使用源颜色 alpha 合成在当前基础背景之上，选中背景也如此。透明控件先在实际背景上合成，不先绘制不透明卡片。`Primary` 背景的 hover 叠加 `OnPrimary` 0.08，pressed 叠加黑色 0.12；实际覆盖色、暗色和自定义强调色必须重新检查对比度。HC 不依赖 alpha 变化：hover 用实线边框，pressed 使用反相填充，selected 使用 `PrimaryContainer` 并显示标记。

**焦点**：2 DIP 宽、距离轮廓 2 DIP，颜色 `Primary`；圆角随轮廓外扩。按钮等仅键盘可见焦点时画环；输入框有焦点时画 2 DIP 内边框。焦点环不得裁剪或与相邻控件重叠遮挡；无法外扩时用内侧等效指示，仍需与相邻颜色至少 3:1。HC 使用黄色双线或等效清晰描边。焦点获得时先立即显示满足对比度的 2 DIP 静态焦点线，再用 100ms 淡入附加光晕；失焦时立即移除静态焦点线并在 100ms 内淡出附加光晕，避免旧控件被误认为仍有焦点。光晕不得作为唯一焦点指示，不脉冲。

### 3.2 动效

| 变化 | 时长 | 曲线 |
| --- | ---: | --- |
| Hover 进入 / 退出 | 120 / 150 | ease-out |
| Pressed 进入 / 释放 | 60 / 120 | ease-out |
| 选择背景、图标 | 120 | ease-in-out |
| 开关轨道与滑块 | 150 | ease-in-out |
| 展开 / 收起 | 180 | ease-out / ease-in |
| 浮层打开 / 关闭 | 120 / 90 | ease-out / ease-in |
| 对话框打开 / 关闭 | 150 / 100 | ease-out / ease-in |
| 进度值程序更新 | 180 | ease-out |
| 导航项指示条、标签页指示条 | 220 | ease-in-out |
| 导航栏展开 / 收起 | 220 | ease-in-out |
| 状态不可插值的标记切换 | 100 | ease-in-out，交叉淡化或保持形状过渡 |

曲线参考 CSS cubic-bezier：`ease-out=(0,0,0.2,1)`、`ease-in=(0.4,0,1,1)`、`ease-in-out=(0.4,0,0.2,1)`；与框架曲线实现不完全一致时优先保持趋势和时长。状态中途反转必须从当前显示值继续，不跳回初始值。指针拖动 slider/range slider 直接跟手，不使用延迟插值；状态、焦点、禁用和可访问性语义立即生效，不等待动画。通常颜色、透明度和装饰动画不改变布局或命中区域；导航栏和展开内容等确需改变布局的动画，其每帧排列、裁剪和命中必须一致，不可点击不可见区域。必要指示不能在动画中完全消失。减少动效、高对比度和安全敏感状态优先于装饰性平滑。

减少动态效果时将可选过渡直接完成，不播放水波纹，禁用持续旋转和位移；不确定进度保留静态视觉及可访问的“进行中”说明。当前接口是否暴露该偏好须在实现时核查；不能声称已支持。

### 3.3 水波纹反馈

水波纹是按下动作的附加反馈，不替代按下状态层或焦点线。适用于 Button、IconButton、ToggleButton、Fab、Chip、SegmentedButton、SplitButton 和可激活的 ListItem、MenuItem、TabItem、导航项；输入文字、拖拽滑块、滚动条、纯布局容器不产生水波纹。CheckBox、RadioButton、ToggleSwitch 保持自身的状态底与选中动画，不额外生成大面积涟漪。

| 项目 | 规则 |
| --- | --- |
| 起点 | 指针按下的控件本地位置，限制在目标交互区域内；键盘激活从目标区域中心开始 |
| 范围 | 圆心到裁剪区域最远点的距离，确保覆盖目标表面；按区域实际形状裁剪，圆角不外溢 |
| 色彩 | 使用该 variant 的内容色；浅色中性最大 alpha 0.10、深色 0.12，强调或危险实色表面使用其内容色 alpha 0.12；合成后须保留文本及焦点的必要对比度 |
| 层级 | 基础表面 → hover/pressed 状态层 → 波纹 → 边框、内容和焦点；不得遮盖文字和焦点线 |
| 扩散 | 半径 0 到目标半径，240ms，ease-out；透明度 0 到目标 alpha，60ms |
| 释放 | 松开后从当前半径继续扩散，同时在 160ms 淡出；快速点击也从当前状态平滑结束 |
| 长按 | 扩散完成后保持当前弱状态，直到释放、取消或禁用，再淡出 |
| 连续输入 | 每个区域最多一个可见波纹；重复按下从当前可见状态平滑转入新波纹，不累积无限动画 |
| 取消 | 拖出取消、失去捕获或控件禁用时立刻取消 pressed 语义，并在 100ms 淡出波纹；销毁时立即停止 |

分段/拆分按钮仅在被按下的片段内裁剪；列表和菜单项不跨越其他行。实色表面上的半透明状态层与波纹叠加需一起做对比度检查，必要时降低波纹强度。HC 不播放半透明波纹，使用边框和实色 pressed 反馈；减少动态时不播放波纹。框架已在 MD3 内部有 `InteractionFeedback` 和按下位置接口，可评估抽取设计包无关机制，但本包的参数及样式独立，其他控件若缺少按下/释放或位置事件须扩展契约，不能假装已有支持。

### 3.4 共享指示条

标签页和单选导航分别拥有一条属于容器的指示条；不是每个项目各自绘制移动条。当前项切换时位置及必要尺寸从**当前显示几何**同步过渡到目标几何，220ms、ease-in-out。标签页使用底部高 2 DIP、圆角 1、Primary 的横条，长度为当前标签宽度减左右各 10 DIP（最小 8 DIP，且不超过标签宽）；导航使用 3×16 DIP 的竖条，垂直居中于选中项。

选中逻辑、文本和可访问状态立即切换，目标项立即有选中背景或其他清晰标记，不能等移动条到达才显示选中；指示条只提供连续方向感，不作为唯一选中信息。快速切换时重定向至新目标，起点为当前显示位置和尺寸。首次出现时直接落在目标位置并 100ms 淡入；无选择或目标被删除时 100ms 淡出并停止，不向任意原点滑动。列表滚动、容器缩放、重排、模式变化或目标尺寸变化时，在同一容器坐标系重新求目标并裁剪到视口；若目标不可见或几何暂不可用，则淡出，几何恢复后在目标位置淡入，避免跨屏飞行。减少动态或 HC 下立即落位，保留明确选中标记。

`TabBackgroundView` 已提供选中标签相对背景的矩形，可按此设计；`NavigationViewView` 当前只提供面板表面几何、`compact`、`reveal`，没有选中导航项矩形，因此导航共享指示条需要新增容器级几何通知/绘制契约并处理滚动与回收，不能仅由独立 `NavigationItemVisual` 猜测其他项位置。

## 4. 操作和选择控件

下文状态未特别说明时均使用 §3。尺寸为最小值；对于不存在公开 `variant()` 的控件，表中若提及外观类型，只是设计描述而非现有 API。

### 4.1 Button

高度 32、最小宽度 64、水平/垂直内边距 12/6、圆角 6、边框 1；图标 16，与文本间距 8。内容较高时增长。

| variant | Rest | Hover / Pressed | 禁用 |
| --- | --- | --- | --- |
| `normal`、空 | 卡片表面、`Outline` 边框、主文字 | 中性状态层 | 禁用背景、边框、文字 |
| `primary` | `Primary`、`OnPrimary`，无可见边框 | 强调色状态层 | 同上 |
| `subtle` | 透明、主文字、无边框 | 中性状态层 | 透明、禁用文字 |
| `outline` | 透明、`Primary` 边框和文字 | 主色低强度状态层 | 禁用边框和文字 |
| `danger` | `Error`、`OnError` | 以 `OnError` 做 0.08 / 0.12 状态层；复核对比 | 禁用背景、边框、文字 |
| `danger-subtle` | 透明、`Error` 文字 | 错误色低强度状态层 | 透明、禁用文字 |

焦点环及水波纹见 §3；不做控件整体缩放或按压圆角变形。高对比度下用实色/边线区分所有状态。

### 4.2 IconButton、ToggleButton、SplitButton、SegmentedButton、Fab

| 控件 | 外观与状态 |
| --- | --- |
| IconButton | 32×32、图标 16、圆角 6。variant `plain`（空，透明）、`normal`、`primary`、`danger`；默认是动作形态，点击不改变选中状态；`toggleable(true)` 后成为可选中形态，点击先切换选中并回调；选中时为选中背景/前景，叠加指针状态；禁用保留选中标识。 |
| ToggleButton | 默认 `normal`，另有 `subtle`。未选沿对应 Button；选中用 `PrimaryContainer` / `OnPrimaryContainer`，并提供可辨识选择标记；混合态用横线。若实际 view 未提供混合状态或标记承载能力，需先扩展契约。 |
| SplitButton | 高 32，箭头区宽 28，分隔线 1，外圆角 6；variant `normal`、`primary`、`danger`。分别对主区/箭头区绘制 hover、pressed；展开状态仅在 view 可用时保持箭头区高亮；按现有键盘模型显示焦点。 |
| SegmentedButton | 高 32，组边框 1、圆角 6，段间单线；段水平内边距 12。未选透明、选中 `PrimaryContainer` 并显示可辨识标记；初始选中项在首次绘制时就着色，不依赖悬停触发。hover/pressed 和波纹只影响目标段，焦点指示当前段。选中颜色 120ms；移动背景不是共享指示条的必选部分。 |
| Fab | 建议图标型 44×44、图标 20、圆角 10、轻阴影。`primary`（空）用强调色，`normal` 用表面及边框；hover/pressed 采用 Button 状态层。是否支持扩展文字样式取决于实际内容接口，不定义未经验证的 `extended` variant。 |

### 4.3 CheckBox、RadioButton、ToggleSwitch

| 控件 | 几何与 Rest | 其他状态及过渡 |
| --- | --- | --- |
| CheckBox | 框 16×16、圆角 4、边框 1，标签间距 8，命中高度至少 32。未选为表面+边框；选中为 Primary+12 DIP 对勾（略小于方框，留出清晰边距）；混合为 Primary+2 DIP 横线，不依赖是否同时勾选。 | hover/pressed 在框外 28×28 状态底；禁用保留对勾/横线。颜色 120ms，标记透明度 100ms。 |
| RadioButton | 外圆 16、边框 1，内圆 8，标签间距 8。选中外线和内圆为 Primary。 | 同上；可在 120ms 内过渡内圆，减少动效时直接显示。 |
| ToggleSwitch | 轨道 36×20，圆角 10，滑块直径 14、内距 3、行程 16。关闭轨道浅色 `#AAB5B5`、深色 `#71817B`，开启 Primary；滑块开启为 OnPrimary，关闭为白色。 | hover/pressed 改变轨道状态层；禁用保留滑块位置；轨道焦点环。位置和颜色 150ms，滑块不放大。 |

### 4.4 Chip

高度 28、圆角 6、水平内边距 10，默认表面、`Outline` 边框；variant `action`（空）为操作，`filter` 为可切换筛选。选中使用 `PrimaryContainer` / `OnPrimaryContainer`，并显示勾选；hover/pressed 在当前底色叠加状态层，焦点独立，禁用保留选择标记。选择过渡 120ms。当前 `Chip` 的 `filter` 名称还参与控件行为，不能仅将它当成可随意改名的视觉样式。

## 5. 输入、数值与进度

### 5.1 TextBox、SearchBox、NumberBox、ComboBox

共同几何：最小高 32、水平/垂直内边距 10/6、圆角 6、边框 1，焦点边框 2（画在内部，不改变布局）。`outline`（空）用卡片表面和 `Outline`；`subtle` 用次级表面，未聚焦时仍须保证输入区域可辨识。此处为本包的建议 variant，具体控件内部组合仍须满足现有契约。

| 状态 | 外观 |
| --- | --- |
| Rest | 正常文字 `OnSurface`；占位符 `OnSurfaceVariant`，占位符不代替标签 |
| Hover | 边框变为 `OnSurfaceVariant`；背景保持稳定 |
| Focus | `Primary` 2 DIP 内边框、插入符 Primary，选择区使用 Primary 0.24 合成且须校验文字对比 |
| Error | `Error` 边框及文字说明；focus 时增加外侧焦点环 |
| Disabled | 禁用背景、边框和文字；不响应输入 |

背景、边框颜色 120ms，焦点线先立即满足可见性要求，附加光晕平滑变化；插入符按 DPI 对齐可见物理像素。IME 组合、下划线和选区使用现有文本输入语义；当前 `TextBoxView` 是否提供错误状态须先确认，未提供时错误示例只能由外部样式表达或扩展接口，不能凭文本推断。

`SearchBox` 左侧图标 16、左距 10、文字间距 8；清除目标 28×28、图标 14，独立 hover/pressed。`NumberBox` 步进区域约宽 28、使用单条分隔线；到边界时仅相应方向的按钮禁用。用户输入在键入/粘贴阶段只接受数字、符号与小数点的合法前缀，非数字字符不进入文本；可选开启自动千分位（默认关闭），程序化写入、提交与步进按三位分组显示。`ComboBox` 箭头区约宽 28；弹出列表采用菜单规则，当前选中项以整行 `PrimaryContainer` 着色和 `OnPrimaryContainer` 文字表示，不占用行首标记槽画大圆点，展开/箭头动画仅在 view 暴露对应状态时启用。`SearchBox` 的内部文本框需继续支持框架内部使用的 `bare` 变体，确保不重复绘制外框；`NumberBox` 的内部文本框也由 `TextBoxVisual` 绘制。

### 5.2 Slider、RangeSlider

轨道高 4，活动段 Primary、非活动段 Outline；滑块直径 14、表面填充、Primary 1 DIP 边框，命中区域至少 28×28。hover 显示直径 24 的浅状态底，pressed/拖动加深，键盘焦点围绕实际滑块；禁用保留活动段与滑块位置但使用禁用色。`RangeSlider` 两滑块间为活动段，焦点或拖动滑块在上层；不改变现有值范围或越界规则。程序和键盘改值可最多 120ms 平滑，拖动直接跟手。

### 5.3 ProgressBar、ProgressRing

`ProgressBar` 常规轨道高 6、圆角 3，活动段 Primary、轨道 OutlineVariant；紧凑样式高 4 为**设计扩展**，若控件无样式接口不得虚构 API。确定进度更新 180ms；不确定进度用移动短段，减少动态时静态显示并配合进行中语义。

`ProgressRing` 默认直径 20、线宽 2，背景轨道 OutlineVariant、进度弧 Primary。不确定时旋转周期约 1200ms；减少动态时静态弧线和进行中语义。暂停/错误仅在控件实际暴露语义时呈现。

## 6. 列表、导航与浮层

### 6.1 List、ListItem、TreeView

`List` 默认透明；项间距建议 2，卡片分组由使用者组合。`ListItem` variant：`standard`（空，单行最小 36、双行最小 56、水平内距 12、圆角 6）、`compact`（28、8、4）、`navigation`（36、10、6）、`card`（独立表面和边框）。布局尺寸按内容增长；不对虚拟化列表引入逐行动画。

Rest 透明，hover/pressed 使用中性状态层，selected 用 PrimaryContainer / OnPrimaryContainer；多选需有勾选等非颜色标记。selected+hover/pressed 叠加对应状态层；焦点与选择分开显示；禁用保留选择标记。颜色变化 120ms。

`TreeView` 行最小 32、每级缩进 16、展开箭头 14、箭头与标题距 6；行状态同 ListItem。收起时箭头朝右、展开时旋转 90° 朝下、120ms；可见子项采用容器裁剪配合 180ms 展开/折叠，不对每项单独启动动画。大型或虚拟化树若无法维持连续几何与正确命中，则使用 100ms 容器透明度过渡；若连这一点也不安全则立即切换并记录限制。聚焦项与选中项可不同。

### 6.2 NavigationView、TabControl、TabItem、Expander

`NavigationView` 的模式及过渡详见 §6.2.1。当前项使用选中容器和前景以及 §3.4 的共享移动指示条，hover、pressed、焦点及波纹按列表规则。

`TabItem` 最小高 36、水平内距 12、间距 2；Rest 透明/次要文字，hover 中性状态层，selected 用表面/主文字，pressed 状态层及按压波纹，禁用文字降级，焦点环独立。背景与文字过渡 120ms；底部共享指示条按 §3.4 平滑移动。`TabControl` 使用 `TabBackgroundVisual` 表达共享指示条和背景，不把内容页自动变成卡片。

`Expander` 标题最小高 36、箭头 14、间距 8；hover/pressed 为中性状态层，收起时箭头朝下、展开时旋转 180° 朝上（120ms）。内容展开/折叠 180ms；若 view 只负责标题绘制、无法控制内容动画，需由控件或布局层提供过渡支持，不在 visual 猜测状态或截获行为。

#### 6.2.1 导航栏展开与收缩

| 项目 | 展开 | 紧凑收缩 |
| --- | --- | --- |
| 面板宽度 | 建议 216 DIP；保留现有可配置宽度 | 建议 56 DIP；保留现有可配置宽度 |
| 行布局 | 高 36、左右边距 8、圆角 6；16 DIP 图标距行左 10，文字距图标 10 | 行高 36，16 DIP 图标水平居中，保留选中背景与左侧 3×16 指示条 |
| 文本及附加信息 | 显示标题、需要的徽标和页脚；文本不足可截断并提供完整名称 | 隐藏可视文本和非必要附加信息；保留可访问名称，悬停或焦点显示完整 Tooltip |
| 状态 | 未选透明；hover/pressed 叠加状态层，选中背景 + 共享指示条，焦点可见 | 同展开状态；圆角选择背景随紧凑行的几何重新适配，图标颜色不突变 |
| 搜索 | 依据现有 `searchVisible` 展示搜索框 | 按当前控件约定隐藏搜索框，不凭空增加搜索按钮 |

面板开合 220ms，ease-in-out。展开：面板宽度从当前值到目标值；图标从窄栏中心连续移动到展开行位置；文本在总进度 35%～85% 由 0 淡入到 1 并裁剪到实际可见区域。收缩：文本在进度 0%～40% 淡出；图标与面板宽度同步移动。选中背景与共享指示条的位置跟随当前帧几何，状态层与波纹分别裁剪到当前行。展开中途反向，从当前面板宽度、图标位置及文本透明度连续回到新目标，不重新初始化或改变当前选择；如果实现使用统一归一化进度，反向时需验证文字曲线不会跳变。

`Left` 关闭宽度为 0、展开时内嵌；`LeftCompact` 关闭保留窄栏、展开时内容让位；`LeftMinimal` 关闭宽度为 0、展开时覆盖内容并同步淡入遮罩。`Top` 在内容区上方固定一条横向导航条：行高取条目自然高度且不小于 48 DIP，条目沿用展开形态的图标+标签外观横向排列，放不下时把尾部条目收进右侧 40 DIP 的 `MoreHorizontal` 溢出按钮及其菜单；面板标题、搜索框、面板底栏与开合按钮在顶部模式隐藏。`Auto` 沿用控件现有断点和实际模式，不通过外观改写行为。模式转换中重算目标、连续衔接；对于 overlay，遮罩的输入拦截与模态语义即刻随打开/关闭生效，关闭中的残留画面不阻挡内容。窗口尺寸持续改变时避免反复重启动画；实际排版、裁剪、点击和无障碍焦点必须与可见位置保持一致。

现有 `NavigationView` 控件负责开合进度，`NavigationViewView` 提供 `reveal`、`compact`。面板条目使用继承自 `ListItem` 的 `NavigationItem` 与独立外观 `NavigationItemVisual`，通过 `compact` 明确切换展开/收起两种形态（展开为 16 DIP 图标 + 文字，收起为居中 16 DIP 图标），开合按钮在展开与收起之间复用同一枚控件。若图标位置和文字透明度没有连续进度可用，需扩展条目/布局契约，把统一进度传入；不能只在 `NavigationViewVisual` 绘制面板而声称条目也已平滑过渡。可见项只维护当前必要动画，不因虚拟化回收而泄漏旧状态。

导航条目的树形结构：`NavigationItemKind::Header` 是不带交互的分组标题（最小高 30、`LabelMedium`、`OnSurfaceVariant`、随层级每级缩进 16），`NavigationItemKind::Separator` 是 9 DIP 高的分隔槽（槽内居中画 1 DIP `OutlineVariant` 线，左右各内缩 8）；普通项可带子项，展开时子项按层级缩进 16 DIP 并排在父项后，可展开项右侧画 12 DIP 圆头描边箭头，收起朝右、展开 120ms 旋转到朝下。紧凑窄栏只保留根级可选项与贴底设置项，隐藏标题、分隔线与二级项；一级可展开项在窄栏被激活时以右侧弹出列表显示二级项（与菜单同外观、支持更深子菜单），一级项悬停显示贴着窗口内侧的标签提示条，宽列表模式不显示这些提示条。页脚条目在设置项上方，`paneFooter` 只在展开时出现。设置项默认使用 `StandardIcon::Settings`；内容标题区的返回按钮使用 `StandardIcon::ArrowLeft`，位于可选开合按钮之后、标题之前。

### 6.3 Menu、MenuItem

菜单表面为浮层表面，边框 OutlineVariant 1、圆角 8、内边距 4、菜单阴影；HC 使用 Outline 明确边界。菜单项最小高 32、水平内距 8、圆角 5、图标列 20、快捷键间距 24。分组标题槽高 32、左右内距 8，文字使用 `OnSurfaceVariant`；分隔线槽高 8，在槽内垂直居中画 1 DIP `OutlineVariant` 横线，左右各内缩 8；分组间隙槽高 10（前组底部内边距 4 + 组间 2 DIP 可见间隙 + 后组顶部内边距 4），不可见、不可交互。

Rest 透明；hover 或键盘高亮使用中性状态层；pressed 加深；checked 显示勾选；只要菜单列中存在标记，未勾选的行也保留行首标记槽位（不画标记、文字不移动）；下拉框等当前选中项使用 `selected` 整行 `PrimaryContainer` 着色与 `OnPrimaryContainer` 前景，不依赖行首圆点；禁用使用禁用内容色并阻止操作；子菜单打开时父项保持高亮（仅在 view 提供状态时）。打开 120ms 淡入、关闭 90ms 淡出；定位、屏幕边缘翻转、关闭和焦点行为由现有菜单控制。

### 6.4 ScrollBar、ScrollViewer、ScrollContentPresenter

滚动条预留布局宽度保持不变；轨道默认透明，视觉滑块常态宽 6、hover 宽 8、最短长度 24、圆角为短边一半。默认 `OnSurfaceVariant` alpha 0.45、hover 0.70、drag 用 Primary；hover 宽度变化 120ms 且中心线不动。命中范围不随视觉滑块缩小，键盘焦点可见；禁用降低对比但保留位置。HC 使用实色描边滑块，不依赖透明度。

`ScrollViewer`、`ScrollContentPresenter` 默认透明；滚动和裁剪由现有控件负责。是否支持悬浮滚动条或独立命中尺寸取决于现有布局与命中测试，非本方案隐含功能。

## 7. 容器、文字、窗口与反馈

### 7.1 Card、Border、Divider

`Card` variant：`outlined`（空，表面 + OutlineVariant 边框）、`filled`（次级表面、无边框）、`raised`（浮层表面、弱边框、轻阴影）；圆角 8。推荐内容内距 16，由应用或现有布局属性决定，不无条件叠加。非交互卡片不画 hover 或 pressed。

`Border` 默认不强加背景、边框或圆角，尊重显式属性。`Divider` variant：`full`（空，1 DIP OutlineVariant，贯穿父控件含其内边距）、`inset`（落在父控件内容区内，即内缩到内边距边界）、`strong`（Outline）；显式 inset 在此之上继续收窄，不响应交互。

### 7.2 TextBlock、Image、VectorImage

`TextBlock` 默认 OnSurface，排版按 TypeScale，透明背景；次要、禁用文本通过实际样式或状态指定，不因其本身不可点击而自动禁用。`Image` 保留原图和透明背景，不自动灰化；`VectorImage` 仅在明确采用单色图标着色时继承前景；两者默认不强制圆角或裁剪。SVG 的放置变换同时缩放 `ScaleWithShape` 描边宽度、偏移与虚线长度，保持放大/缩小时图标线宽比例一致；`non-scaling-stroke` 仍保持屏幕 DIP 宽度。

### 7.3 Badge、Tooltip、Snackbar

`Badge` 小圆点 8×8，文字徽标最小高 18、单数字最小宽 18、水平内距 5、圆角为高度一半；默认 Primary / OnPrimary。中性、危险、低强调徽标是可选设计扩展，**当前若无 variant 接口则不是现有 API**。内容语义立即更新，可视文字以 100ms 交叉淡化，不弹跳；减少动态时直接更新。

`Tooltip` 使用 InverseSurface / InverseOnSurface，圆角 6，水平/垂直内距 10/6，字号 12，轻阴影；打开/关闭 120/90ms 淡入淡出，延迟由现有行为控制。

`Snackbar` 使用 InverseSurface / InverseOnSurface，操作色 InversePrimary，圆角 8，内距水平 16、垂直 12，浮层阴影。操作项 hover/pressed 叠加前景状态层；进入 150ms 淡入并可上移至多 8 DIP，退出 100ms 淡出；减少动态时不位移。自动关闭、暂停和结果遵循现有控件语义。

### 7.4 Dialog、DialogAction

模态遮罩浅色黑色 alpha 0.40、深色 0.60；容器浮层表面、OutlineVariant 1、圆角 12、内距 24、Dialog 阴影。标题与正文间距 12，正文与操作区 24，按钮间距 8。主操作 `primary`，次操作 `normal` 或 `subtle`，危险操作 `danger`；顺序由应用和平台约定决定。

遮罩 120ms、容器 150ms 淡入，退出 100ms 淡出；无明显缩放。键盘焦点约束、Escape、默认按钮、动作结果和可访问对话框语义由现有行为负责。HC 用实线边框，不依赖半透明遮罩区分。

### 7.5 SplitView、TitleBar、Page、Frame

`SplitView` 内容背景 Surface，面板可用 SurfaceVariant，分隔线 OutlineVariant 1；展开/收起建议 180ms，覆盖或挤压遵循实际 `SplitViewMode`。状态或动画由现有控件契约支持后才启用，不能让视觉遮罩拦截本不该拦截的区域。

`TitleBar` 建议高 40，图标 16、左距 12，标题 13/20、字重 500，Surface 背景、底部弱分隔线。普通窗口按钮 hover/pressed 采用中性状态层；关闭按钮 hover 使用 Error / OnError，pressed 使用更强状态；窗口失焦时标题降为次要文字。拖拽、双击、命中区、系统菜单和无障碍必须保持 Windows 实现，不由样机模拟。

`Page`、`Frame` 默认透明，不强制侧栏、卡片或固定页面边距；导航与历史行为不变。

### 7.6 布局与基础承载

`Canvas`、`Dock`、`Grid`、`Stack`、`Wrap`、`Repeat`、`VirtualRowsPanel` 默认透明、无边框和阴影；它们负责承载或布局，不因设计包强加装饰。`dialog_action.hpp`、`menu_types.hpp`、`selection_mode.hpp`、`snackbar_result.hpp` 定义行为数据而非独立视觉控件，无单独外观。

## 8. 无障碍与平台适配

1. 普通文字及控件文字目标至少 4.5:1；必要图标、边界、焦点与相邻色至少 3:1。禁用态不以此作为可用状态保证，但仍需可辨识。透明状态层按实际背景合成后测量；表内颜色并非所有可能组合都已验证。
2. 使用选择标记、错误文本、焦点线及语义状态，不只依靠颜色。标签、可访问名称、键盘顺序、屏幕阅读器角色与值由控件/平台提供，外观不可破坏。
3. 本文 HC 表是固定基线。系统对比度主题、系统颜色变化和减少动效偏好是否已接入需单独核查；若未接入，属于实现工作，不得宣称已支持。系统颜色接入后使用系统配对色，并在切换时刷新主题。
4. 所有 DIP 经实际 DPI 缩放；1 DIP 描边按渲染器规则对齐物理像素，避免 125%、150%、200% 下变成不可见或不均匀的细线。测试长文本、中文及回退字体，不能裁剪；焦点环及弹层避免被祖先裁切。
5. 应用自定义强调色与显式前景/背景可能破坏对比：主题生成器应检测或向开发者报告，不默默声称合规。

## 9. JewelUI 集成方案

1. 增加 `jewel::style::everyday::Design` 与独立 token 构建，满足现有 `DesignPack`；补齐上述颜色、15 个字体、形状、全部 elevation/motion token、材质、密度及强调色。
2. 增加独立 visuals 目标，实现 `control_visual.hpp` 中每个工厂；允许抽取**不绑定 MD3 样式**的通用几何、图标、焦点或动画辅助代码。不要靠链接 MD3 visuals 当作静默回退，也不要出现重复工厂符号。
3. 修改 `cmake/DesignSelection.cmake`、`cmake/JewelTargets.cmake` 与相关 preset，新增 `everyday` 并作为新配置默认，继续支持 `md3`。现有 CMake cache 保留旧值，须明确告知使用者重新配置；运行时可切换设计包并非本方案。
4. 外观依赖控件传入的 view、host 和几何，状态不可推断。特别核查焦点来源、错误、组合态、展开、减少动效和高对比度输入：没有数据就记录缺口并设计显式契约，不把建议外观冒充现有能力。
5. `SearchBox` 内部 `TextBoxVisual` 的 `bare` 契约、`NumberBox` 子文本框、Tab 背景及菜单组合必须一起覆盖；显式样式通过 `VisualHost` 合并。variant 的变更可能影响现有应用，但主题包已在编译期确定，应用应针对所选包使用其名称；不要求新包支持 MD3 variant。
6. 将现有测试中硬编码 `ActiveDesign=md3` 的断言限定于 MD3 构建；新增 everyday 自身测试，不能把 MD3 专项测试误当作新默认包测试。文档、画廊与预设应清楚区分“设计方案”和“已实现”。

## 10. 验收矩阵

以下是实现完成的验收要求，**并非本文已执行的测试**：

| 类别 | 必须覆盖 |
| --- | --- |
| 构建 | Windows 支持的编译器及构建预设；默认 `everyday` 和显式 `md3` 分别配置、编译、链接和运行；验证已有缓存行为 |
| 控件 | 本文全部控件及每个实际 visual 工厂；默认与公开 variant；复合控件子部件不重复绘制 |
| 状态 | 默认、hover、pressed、focus-visible、disabled、selected/checked/indeterminate；适用时验证 error、展开和组合态 |
| 过渡 | 水波纹的起点、裁剪、快速点击、长按、取消和重复输入；导航及标签共享指示条连续重定向、滚动/删除；导航展开收缩各模式与反向，时长、布局、命中、拖动跟手、减少动态；视觉结束后状态正确 |
| 主题 | 浅色、深色、HC 基线，自定义强调色与显式样式覆盖；对所有实际文本、必需边界、焦点组合测对比度 |
| 输入 | 鼠标、键盘、焦点顺序、IME、选择文本、组合状态、禁用、屏幕阅读器角色和名称 |
| 布局 | 100%、125%、150%、200% DPI；字体放大、长文本、中文回退、窄窗口、裁剪和命中一致 |
| 浮层 | 定位、边缘翻转、遮罩、焦点保持/恢复、关闭、阴影、裁剪，以及动画中输入目标 |
| 回归 | 分别运行已有单测和适用的画廊/golden；MD3 原有外观与行为不因新增包变化 |

画廊应同时给出固定状态对照和真实可交互控件。截图在相同 DPI、字体、窗口尺寸和主题下比较；窗口阴影及文本抗锯齿差异按现有 golden 流程处理。提交前的最终视觉验收须在 Windows 实机或等效可观察环境完成。
