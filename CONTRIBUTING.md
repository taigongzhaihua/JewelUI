# 贡献指南

## 提交信息规范

JewelUI 采用简化版的 [Conventional Commits](https://www.conventionalcommits.org/) 格式，便于生成变更日志、筛选历史与自动化发布。

### 基本格式

```text
<type>(<scope>): <summary>

[optional body]

[optional footer(s)]
```

示例：

```text
docs(ui): 补充窗口缩放与异步布局
docs(renderer): 明确 SDF 生成位置与缓存策略
feat(ui): 添加 Button 控件
fix(renderer): 修复 swapchain 重建时的资源泄漏
refactor(graphics)!: 统一 Brush 公开入口

BREAKING CHANGE: 图像不再有独立的绘制入口，改用 `drawShape` + `ImageBrush`。
```

### type

| type | 用途 |
| --- | --- |
| `feat` | 新功能 |
| `fix` | 缺陷修复 |
| `docs` | 设计文档、注释、示例说明 |
| `refactor` | 不改变外部行为的重构 |
| `perf` | 性能优化 |
| `test` | 测试或测试基础设施 |
| `build` | CMake、依赖、编译选项、打包 |
| `ci` | CI/CD 配置 |
| `style` | 仅格式调整，不改变逻辑 |
| `chore` | 仓库维护、工具链杂项 |
| `revert` | 回滚既有提交 |

### scope

scope 使用小写 ASCII，按主要影响范围选择：

| scope | 范围 |
| --- | --- |
| `foundation` | 对象模型、属性、绑定、调度器、线程模型 |
| `graphics` | 画刷、SDF、路径、SVG、命中测试、裁剪 |
| `renderer` | Vulkan、合批、合成、资源管理 |
| `text` | FreeType、HarfBuzz、文本布局 |
| `ui` | Element/Widget、布局、控件、动画 |
| `window` | 窗口模式、DWM、视口与窗口生命周期 |
| `platform` | 平台抽象与 Win32 实现 |
| `build` | 构建、依赖封装、测试与发布 |
| `style` | 设计语言、主题、token |
| `customization` | 控件模板、行为、自定义控件 |
| `api` | 跨模块的公开 API 调整 |
| `repo` | 仓库配置、贡献流程、工具链 |

不限定 scope 时必须能清晰表达影响范围；跨多个模块的改动优先使用 `api`，或在 body 中列明范围。

### 标题与正文

- 标题使用祈使语气，中文或英文均可，不加句号，建议不超过 72 个字符。
- 一个提交只做一件逻辑上的事；不要把格式化、重构和功能混在一起。
- body 说明“为什么”和影响，不只复述 diff；建议每行不超过 72 个字符。
- 破坏性变更必须同时使用 `!` 和 `BREAKING CHANGE:` footer。
- 关联 issue 使用 footer，例如 `Refs: #12`、`Closes: #34`。
- AI 辅助完成的提交保留 `Co-authored-by:` trailer。
- 不提交构建产物、编辑器状态、缓存、日志或任何密钥；这些内容应写入 `.gitignore`。

### 分支命名

- `main`：稳定设计/发布分支。
- `feat/<topic>`：新功能。
- `fix/<topic>`：缺陷修复。
- `docs/<topic>`：文档或设计更新。
- `refactor/<topic>`：重构。

### 提交前检查

```powershell
git status --short
git diff --check
```

确认暂存区只包含本次提交相关的文件；文档提交至少检查 Markdown 代码围栏和表格是否完整。

### 构建与临时产物

构建、安装、测试与临时产物一律放在源码树之外，保持仓库根目录只含源码与配置：

- CMake 预设的 `binaryDir` 指向与仓库同级的 `../JewelUI-build/<preset>`，`installDir` 位于其下。
- 手工编译验证时把输出写到 `%TEMP%`，并显式指定 `/Fo`、`/Fe` 等输出路径。
- 若仓库根出现 `build/`、`*.obj`、日志等产物，先清理再提交；`git status --short` 只能显示预期文件。

### 改公开头文件之后：陈旧的目标文件

MSVC 的增量构建按**时间戳**判断目标文件是否过期。如果编译与编辑并发发生（IDE 保存即构建、
另一个构建目录同时在编、或者文件系统时间戳只到秒），目标文件可能比它编译时用的头文件
**更新**——内容却是旧的，于是以后再也不重建。头文件里改了类布局时，LTCG 预设会在链接期
把这件事暴露出来：

```text
LINK : warning C4743: "const jewel::Widget::`vftable'" 具有不同的大小: 168 和 160 字节
LINK : error C2220: 以下警告被视为错误
LINK : fatal error LNK1257: 代码生成失败
```

看到 `C4743` 不要先怀疑源码：它的含义是"同一个类被两个不同版本的头文件各编译了一次"，
也就是构建目录里混着新旧目标文件。把改过的头文件 mtime 推到当前时间，让它之后的
目标文件全部重建即可（比 `--clean-first` 快得多）：

```powershell
foreach ($header in @('include/jewel/ui/widget.hpp')) { (Get-Item $header).LastWriteTime = Get-Date }
cmake --build ../JewelUI-build/windows-msvc-release --config Release
```

改的是**类布局**（加虚函数、加成员）时尤其要跑一遍：没有 LTCG 的预设不会报 `C4743`，
它会安静地链上两套 vftable，然后在运行期按错误的槽位调虚函数。

### 注释规范

代码注释遵循 [docs/COMMENT_STYLE.md](docs/COMMENT_STYLE.md)，按三层区分：

- `include/jewel/**` 的公开实体使用完整 Doxygen 文档（`@brief`/`@param`/`@return`/`@throws` 等）；
- `src/**` 内部头文件与 `detail` 声明使用精简接口注释，重点写契约、所有权与线程约束；
- `.cpp` 实现使用 `//` 说明“为什么”，不复述代码。

只改注释的提交使用 `docs(<scope>): 重写 <模块> 注释`，与行为变更分开提交。
提交前运行注释检查与构建：

```powershell
python3 tools/check_comments.py --all
python3 tools/verify_comment_diff.py
cmake --build ../JewelUI-build/windows-msvc-debug --config Debug
ctest --test-dir ../JewelUI-build/windows-msvc-debug -C Debug -R comment_style
```

`verify_comment_diff.py` 对比工作区与 Git 基线的“去注释代码签名”，用于确认
批量注释改写没有夹带代码变更。

### 测试支撑代码

多个测试文件共用的探针与夹具统一放在 `tests/support/`，用 `#include "support/xxx.hpp"` 引入
（`tests` 目录已加入各测试目标 include 路径），不要在每个测试文件里各写一份——副本会悄悄
长出不同语义，例如子控件排布用父坐标还是自身坐标，让不同测试断言出互相矛盾的行为。

- `support/ui_probes.hpp`：最小控件探针 `FixedSizeWidget`、`StackPanel`、`PaintProbe` 与
  `arrangeOver()`，UI 单测与 golden 测试共用。
- `support/test_font.hpp`：`testFontPath()`，返回系统字体路径；返回空表示跳过该用例。
- `support/assert_sink.hpp`、`support/exception_sink.hpp`：断言/异常钩子的收集器。
- `support/golden_fixture.hpp`：离屏渲染夹具。

### 可选：提交模板

启用仓库内的提交模板：

```powershell
git config commit.template .gitmessage
```

模板只提供格式提示，最终提交信息仍应遵循本规范。
