# JewelUI 注释规范

| 项目 | 内容 |
| --- | --- |
| 版本 | v1.0 |
| 状态 | 生效 |
| 适用范围 | `include/`、`src/`、`samples/`、`tests/`、`cmake/`、`shaders/` |
| 注释语言 | 简体中文；标识符、类型名、协议名与代码片段保持英文 |
| 编码 | UTF-8（无 BOM）、LF、行宽不超过 100 显示列（CJK 字符按 2 列计） |
| 强制检查 | `tools/check_comments.py`，由 CTest 目标 `comment_style` 调用 |

本规范把注释分成三层，每层面向不同读者、回答不同问题、使用不同写法。
一条注释只属于一层；不要用实现层的写法写公开文档，也不要把公开文档复制进实现。

---

## 1. 三层注释模型

| 层级 | 位置 | 标记 | 读者 | 必须回答的问题 |
| --- | --- | --- | --- | --- |
| 公开 API 文档注释 | `include/jewel/**` 中用户可直接使用的实体 | `///` + 完整 Doxygen | 框架使用者 | 这是什么、何时用、参数与返回值、失败与异常、线程与生命周期、示例 |
| 内部接口注释 | `src/**/*.hpp`、`src/**/*.h`、公开头文件中的 `detail` 声明 | `///` + 精简 Doxygen | 同模块维护者 | 契约是什么：前置/后置条件、所有权、生命周期、线程约束、不变量 |
| 内部实现注释 | `.cpp` 函数体、匿名命名空间中的实现 | `//` 普通行注释 | 代码维护者 | 为什么这样做：算法要点、隐含不变量、常量来源、平台 workaround、性能取舍 |

判定规则：

1. 出现在 `include/jewel/**` 且不属于 `jewel::detail` 的实体，按公开 API 处理。
2. `jewel::detail` 中的实体，即使位于公开头文件，也按内部接口处理。
3. `.cpp` 中的一切注释按内部实现处理；`.cpp` 不使用 `///`，避免被 Doxygen 收录。

---

## 2. 通用规则

### 2.1 内容

- 注释解释**为什么**与**约束**，不复述代码已经表达的事实。
- 行为、前置条件、返回值、线程模型发生变化时，必须在同一提交内更新注释。
- 写明单位、取值范围、默认值与空值语义；例如“单位 DIP”“负值按 0 处理”“空表示无”。
- 使用中文全角标点（`，。：；`）；括号包裹纯英文或代码时使用半角 `()`，包裹中文时使用全角 `（）`。
- 中文与英文单词、数字之间加一个半角空格，例如“返回 `Widget` 的引用计数”。
- 代码标识符、类型名、函数名一律用反引号包裹，例如 `` `Element::withKey()` ``；不要用 `@c`。
- 引用设计文档时写成“设计 05 §7.3”，保留 `§` 与编号，便于全文检索。
- 陈述事实，不使用“我们”“你”“笔者”；不使用感叹号。
- 不写作者签名、日期、变更历史；这些信息由版本控制提供。
- 不保留被注释掉的代码；需要时从历史中恢复。

### 2.2 排版

- 文档注释统一使用 `///`，每行一个 `///`，`///` 后跟一个空格。
- 不使用 `/** ... */` 块注释。
- 文档段落之间用空注释行 `///` 分隔。
- 行宽不超过 100 显示列。中文按 2 列计算，制表符禁止使用。
- `///<` 只用于同一行末尾的字段、枚举值与宏参数说明。
- 注释内容与 `//`、`///` 之间保留一个空格；行尾注释与代码之间保留一个空格。
- 文件使用 UTF-8（无 BOM）与 LF；`.editorconfig` 与 `.gitattributes` 已固定该约定。

### 2.3 禁止事项

- 禁止 `// 设置 x 为 1` 这类逐行翻译代码的注释。
- 禁止无退出条件的 `TODO`/`FIXME`；必须写清触发条件或完成标准。
- 禁止把公有文档写成实现笔记，例如暴露私有成员、缓存布局或锁的实现。
- 禁止在公开头文件中写内部链接地址、临时工单号或未公开的设计草稿。

---

## 3. 公开 API 文档注释

### 3.1 覆盖要求

`include/jewel/**` 中每个公开实体都必须有文档注释：

- 命名空间、类、结构体、枚举、联合、别名、宏、常量；
- 所有公开成员函数、构造函数、析构函数、运算符、数据成员；
- 每个枚举值；
- 每个函数模板与类模板的模板参数；
- 每个具名函数参数与非 `void` 返回值。

不适用时不写对应标签：`void` 函数不写 `@return`，无参数函数不写 `@param`，
不抛异常的 API 不写 `@throws`。**适用即必须写**，不允许遗漏。

### 3.2 结构顺序

一个文档块按以下顺序书写，缺省项跳过：

```text
@brief → 详细说明 → @tparam → @param → @return → @throws → @pre → @post
→ @par 线程安全 → @par 生命周期 → @note / @warning → @see → @deprecated / @todo
→ @code 示例 @endcode
```

- `@brief` 是一句话摘要，使用名词短语或动词短语；句号可省略，同一文件内保持一致。
- 详细说明与 `@brief` 之间用空注释行分隔，使用完整句子并以句号结尾。
- `@param` 顺序必须与声明中的参数顺序一致。
- 指针与引用参数若是输出或输入输出，必须写方向：`@param[out]`、`@param[in,out]`；
  按值传递的参数不写方向。
- `@param` 说明语义、单位、有效范围与默认值，不重复类型。
- `@return` 说明成功时的值；返回 `Result<T>` 时同时说明失败条件。
- `@throws` 只在函数可能抛出异常时出现，格式为 `@throws 类型 条件`。
- 线程约束统一写在 `@par 线程安全` 小节，取值限定为：
  `线程安全。`、`仅限 UI 线程。`、`仅限创建它的调度器线程。`、
  `可在任意线程调用。`、`调用方负责同步；内部不加锁。`
- 所有权与生命周期统一写在 `@par 生命周期` 小节，例如“返回的指针在下次逐出前有效”。

### 3.3 类与结构体

类文档必须说明职责、创建方式、所有权模型与线程归属；不要罗列成员。
值类型（如 `Color`、`Rect`）说明比较语义与规范化约定。
句柄类型（如 `Ref<T>`、`Element`）说明复制成本与共享语义。

### 3.4 枚举

枚举整体写一个文档块；每个枚举值使用 `///<` 尾注，说明语义而不是重复名字。

```cpp
/// @brief 描边端点形状。
enum class LineCap {
    Butt,   ///< 在端点处平直截断。
    Round,  ///< 以端点为圆心、线宽为直径的半圆。
    Square, ///< 向端点外延伸半个线宽的方形。
};
```

### 3.5 示例

可执行示例放在文档块末尾：

```cpp
/// @code{.cpp}
/// auto button = make<Button>();
/// button->text("确定");
/// @endcode
```

示例必须引用真实存在的 API，并在对应模块的测试或示例中可编译。

### 3.6 完整示例

```cpp
/// @file
/// @brief 有符号距离场形状基类。

namespace jewel {

/// @brief 可绘制与命中测试的几何形状。
///
/// 形状只描述几何，不持有画刷；着色由 `Brush` 与 `PaintContext` 完成。
/// 具体形状（矩形、椭圆、路径）通过 `Shape::bounds()` 与
/// `Shape::distance()` 提供统一的 SDF 查询。
///
/// @par 线程安全
/// 不可变形状可跨线程共享；可变形状由调用方负责同步。
/// @par 生命周期
/// `Shape` 由 `Ref<T>` 管理，命中测试期间必须保持存活。
class JEWEL_API Shape {
public:
    virtual ~Shape() = default;

    /// @brief 形状的轴对齐包围盒，单位 DIP。
    /// @return 包围盒；空形状返回空矩形。
    virtual Rect bounds() const noexcept = 0;

    /// @brief 点到形状边界的有符号距离。
    /// @param[in] point 查询点，单位 DIP。
    /// @return 形状内部为负、外部为正、边界为零。
    virtual float distance(Point point) const noexcept = 0;
};

} // namespace jewel
```

---

## 4. 内部接口注释

内部接口是模块之间的契约，读者是维护同一模块的工程师。它不重复公开文档，
只补充调用方必须知道、但无法从类型看出来的信息。

### 4.1 覆盖要求

- 每个内部头文件必须有 `@file` 与 `@brief`，并标注 `@warning 内部接口：...`。
- 每个命名空间、类、结构体、枚举、别名与函数必须有 `@brief`。
- 以下信息**必须**在非显然时写明：
  - 所有权：谁创建、谁释放、指针/引用在什么范围内有效；
  - 线程：可在哪些线程调用，是否需要外部加锁；
  - 前置与后置条件：`@pre`、`@post`；
  - 失败语义：返回空、返回错误码、断言还是未定义行为；
  - 不变量：调用前后必须成立、且无法由类型表达的条件；
  - 复杂度：仅当会影响调用方决策时（例如“每帧 O(n)”）。
- 不要求逐参数写 `@param`；参数含义显然时省略，含义不显然时必须写。
- 不写实现细节（具体容器、锁的类型、缓存淘汰算法）；这些属于实现层。

### 4.2 文件头

```cpp
/// @file
/// @brief 字形缓存内部接口：请求到图集条目的映射与逐出策略。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI，可随实现调整。
```

### 4.3 示例

```cpp
/// @brief 线程安全：UI 线程与布局线程可并发请求字形。
///
/// 返回的条目在下次逐出前有效；调用方必须在持锁期间复制所需字段，
/// 不得把指针留到下一帧。
/// @pre `face` 非空且已完成加载。
/// @post 未命中时会光栅化并可能触发一次页面逐出。
Result<GlyphEntry> acquire(const std::shared_ptr<FontFace>& face,
                           std::uint32_t glyphId,
                           float pixelSize);
```

### 4.4 `detail` 命名空间

公开头文件中的 `detail` 命名空间必须说明其存在理由，例如：

```cpp
namespace detail {

/// @brief 元素数据的类型擦除访问入口。
///
/// 公开头文件只暴露句柄；属性表、载荷与命令的实际布局定义在
/// `src/ui/element_internal.hpp`，避免把实现细节写进 ABI。
class ElementAccess;

} // namespace detail
```

---

## 5. 内部实现注释

实现注释解释代码为什么长这样。没有非显然信息的函数不需要注释。

### 5.1 必须写注释的场景

- 非显然算法：给出思路、边界条件与正确性依据；引用外部来源时写明出处。
- 魔数：说明数值来源（设计规范、平台常量、实测阈值）。
- 并发：锁的顺序、哪些状态受哪把锁保护、为何可以无锁读取。
- 生命周期：资源在何处获取、何处释放、异常路径如何回滚。
- 平台与编译器 workaround：写明系统版本、编译器缺陷编号与移除条件。
- 性能取舍：为何选择 O(n²) 而不是哈希、为何复制而不是共享。
- 跨模块隐式契约：调用方必须满足但类型无法表达的条件。

### 5.2 不写注释的场景

- getter/setter、简单转发、显而易见的循环与条件。
- 对代码逐句翻译。
- 注释掉的旧实现、调试输出、个人标记。

### 5.3 格式

- 统一使用 `//`，中文正文，行宽不超过 100 显示列。
- 函数内部较长时可用分节注释：`// --- 解析轨道定义 ---`，仅在函数超过约 60 行或阶段明显时使用。
- `TODO` 格式：`// TODO(<scope>): <条件与退出标准>`，`scope` 与提交 scope 一致，例如
  `// TODO(renderer): 等 GPU 时间戳查询可用后改为按帧统计。`
- 临时兼容代码必须写明移除条件，例如
  `// Windows 10 1809 之前没有 GetDpiForWindow，回退到设备上下文查询。`
- 断言前的假设用一句话说明来源，例如
  `// 调用方保证 span 非空；空输入在入口处已被拒绝。`

### 5.4 示例

```cpp
std::vector<float> resolveTracks(const std::vector<GridLength>& definitions,
                                 const std::vector<float>& requirements,
                                 float available,
                                 float spacing) {
    // 无界约束下星号轨道无法按比例分配，退回内容尺寸；
    // 用 -1 作为哨兵，避免与合法的 0 可用宽度混淆。
    const float leftover =
        std::isfinite(available) ? (std::max)(available - fixedTotal - gaps, 0.0f) : -1.0f;
    ...
}
```

---

## 6. Doxygen 标签

### 6.1 允许的标签

`@file`、`@brief`、`@tparam`、`@param`、`@return`、`@retval`、`@throws`、
`@exception`、`@pre`、`@post`、`@note`、`@warning`、`@see`、`@sa`、
`@deprecated`、`@todo`、`@par`、`@code`、`@endcode`、`@ref`、`@name`、
`@{`、`@}`。

- 不使用 `@author`、`@date`、`@version`、`@copyright` 等元数据标签。
- 不使用 `@c`、`@p`；标识符统一用反引号。
- `@par` 只使用固定小节名：`线程安全`、`生命周期`、`复杂度`、`实现说明`。
- `@retval` 仅在需要区分多个具名返回值时使用；`Result<T>` 用 `@return` 统一说明。

### 6.2 标签与 Markdown

- Doxygen 按 Markdown 解析：列表用 `-`，代码用反引号或 `@code`，强调用 `**粗体**`。
- 不在 `@brief` 中使用换行；需要多段说明时另起详细段落。
- 链接使用 `@ref` 或相对路径 Markdown，不写绝对路径。

---

## 7. 文件头与命名空间

### 7.1 公开头文件

```cpp
/// @file
/// @brief 声明式元素 `Element` 与附加布局属性。
```

`@file` 不带文件名，重命名文件时无需同步修改。

### 7.2 内部头文件

```cpp
/// @file
/// @brief 布局引擎内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。
```

### 7.3 实现文件

`.cpp` 不使用 `@file`。需要文件级说明时使用普通注释：

```cpp
// 实现说明：字形缓存按帧号做 LRU，帧号由 GlyphCache::beginFrame() 推进。
```

### 7.4 命名空间

- 公开命名空间写 `@brief`，说明该层职责。
- 关闭命名空间统一写 `} // namespace jewel::detail` 或 `} // namespace jewel`。
- 不使用匿名命名空间级别的文档注释；匿名命名空间中的实现按第 5 节处理。

---

## 8. 术语表

同一概念只使用一个中文译名；代码标识符保持原文。

| 英文 | 中文 | 备注 |
| --- | --- | --- |
| Widget | 控件 | 运行时对象 |
| Element | 元素 | 声明式描述 |
| Control | 控件基类 | 首次出现写 `Control` |
| Part | 部件 | 模板中的具名部分 |
| Template | 模板 | 控件模板 |
| Behavior | 行为 | 附加行为 |
| Property | 属性 | |
| Binding | 绑定 | |
| Computed | 计算值 | |
| Observable | 可观察对象 | |
| Dispatcher | 调度器 | |
| Reconciler | 协调器 | |
| Layout | 布局 | |
| Snapshot | 快照 | |
| Scene | 场景 | |
| Display list | 显示列表 | |
| Atlas | 图集 | |
| Glyph | 字形 | |
| Rasterizer | 光栅化器 | |
| Shaper | 整形器 | |
| Fallback | 回退 | 字体回退 |
| Design pack | 设计包 | |
| Theme | 主题 | |
| Brush | 画刷 | |
| Shape | 形状 | |
| Stroke | 描边 | |
| Dash | 虚线 | |
| Transform | 变换 | |
| DIP | 设备无关像素 | 首次出现写全称 |
| SDF | 有符号距离场 | |
| Swapchain | 交换链 | |
| Pipeline | 管线 | |
| Descriptor | 描述符 | |
| Batch | 批次 | |
| Instance | 实例 | |
| Golden image | 黄金图像 | |

---

## 9. 检查工具

### 9.1 运行方式

```powershell
python3 tools/check_comments.py                 # 检查公开头文件
python3 tools/check_comments.py --all           # 检查公开头文件与内部头/实现
python3 tools/check_comments.py --files include/jewel/ui/widget.hpp
```

`tests/CMakeLists.txt` 会注册 CTest 目标 `comment_style`；配置阶段找到 Python 3
时自动启用。

### 9.2 检查内容

所有文件：

- UTF-8 编码、无 BOM、LF、无制表符、无行尾空白。
- 注释行宽不超过 100 显示列。
- `@brief` 必须包含中文。

公开头文件（`include/jewel/**`，`jewel::detail` 除外）：

- 必须有 `@file` 与 `@brief`。
- 每个 `///` 文档块必须以 `@brief` 开头，或属于 `@file`、`@name`、`@{`、`@}`。
- `JEWEL_API` 实体与命名空间级 `class`/`struct`/`enum`/`union`/`using`/宏必须有文档块。
- 公开成员必须有文档块。
- `@param`/`@tparam` 名称必须与声明中的参数一致，非 `void` 函数必须有 `@return`。
- 标签必须在白名单内。

内部头文件与实现文件：

- 内部头文件必须有 `@file` 与“内部接口”警告。
- `.cpp` 不得出现 `///`。
- 内部接口的 `@brief`、字段说明与契约由代码评审保证：这些实体数量大、
  形态多变，脚本只强制文件头与标记层级，避免用脆弱的启发式解析误报。

### 9.3 只改注释的验证

批量重写注释时，用工作区文件与 Git 基线的“去注释代码签名”对比，确认没有
顺带改动代码：

```powershell
python3 tools/verify_comment_diff.py                 # 检查全部改动文件
python3 tools/verify_comment_diff.py <文件...>       # 检查指定文件
```

输出“仅注释改动”才算通过；若提示“代码 token 发生变化”，必须回退该文件的
非注释改动。

### 9.4 与 clang 的配合

Clang 构建可额外启用 `-Wdocumentation` 校验参数、返回值与标签一致性；
MSVC 没有等价检查，因此以 `check_comments.py` 为基线。

---

## 10. 迁移顺序与提交

按依赖顺序分批重写，每批单独提交，便于审查与回滚：

1. `include/jewel/core`
2. `include/jewel/graphics`
3. `include/jewel/text`
4. `include/jewel/style`
5. `include/jewel/ui`（顶层，再 `controls`、`templates`、`behaviors`）
6. `src/` 内部头文件（`core`、`graphics`、`text`、`style`、`ui`、`render`、`platform`）
7. `src/` 实现文件（同上顺序）
8. `samples/`、`tests/`、`cmake/`、`shaders/`

提交信息使用 `docs(<scope>): 重写 <模块> 注释`；只改注释的提交不得混入行为变更。
每批完成后运行：

```powershell
python3 tools/check_comments.py --all
python3 tools/verify_comment_diff.py
cmake --build ../JewelUI-build/windows-msvc-debug --config Debug
ctest --test-dir ../JewelUI-build/windows-msvc-debug -C Debug -R comment_style
```

当前状态（2026-12）：`include/jewel`、`src`、`samples`、`tests` 的 C++ 注释，
以及 `cmake/`、`shaders/` 的配置/着色器注释均已完成迁移。`include/jewel` 与
`src` 纳入 `comment_style` 自动检查；其余目录按第 11 节由评审保证，后续新增
代码继续遵循本规范。

---

## 11. 其他文件

### 11.1 CMake

- 使用 `#` 中文注释，解释“为什么这样配置”，不复述命令。
- 选项名、目标名、变量名保持英文；注释中引用时用反引号。
- 每个自定义函数与宏在定义上方写一句用途；参数含义不显然时逐条说明。
- 不写作者、日期与变更历史。

### 11.2 着色器

- 使用 `//` 中文注释；入口、资源绑定与数学近似必须说明。
- 平台/驱动 workaround 写明适用条件。
- 注释行宽不超过 100 显示列。

### 11.3 测试与示例

- 测试用例名保持英文；用例上方的 `//` 注释说明验证的行为与边界。
- 示例代码中的注释面向使用者，按公开 API 标准书写，可保留简短示例说明。

---

## 12. 评审清单

- [ ] 注释层级正确：公开文档不写实现细节，实现注释不冒充公开文档。
- [ ] 公开实体无遗漏：类、枚举值、成员、参数、返回值均有说明。
- [ ] `@brief` 是一句话且包含中文；详细说明与摘要分离。
- [ ] 参数顺序、名称与声明一致；输出参数标注方向。
- [ ] 单位、范围、默认值、空值语义明确。
- [ ] 线程安全与生命周期在需要时写明。
- [ ] 实现注释解释“为什么”，没有逐行翻译代码。
- [ ] 无注释掉的代码、无无主 `TODO`、无历史变更记录。
- [ ] 行宽、编码与标点符合第 2 节。
- [ ] `comment_style` 检查通过，构建与测试无回归。
