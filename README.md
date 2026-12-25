# JewelUI

JewelUI 是一个声明式、面向对象、GPU 驱动的 C++20 桌面 UI 框架。它用统一的控件树描述窗口、页面、布局、文本与交互控件，由框架完成元素协调、布局、绘制、命中测试、动画与合成；所有可见内容的着色统一走画刷与 SDF 渲染管线。

> 当前处于早期开发阶段（v0.1.0），公开 API 尚未稳定，部分设计目标仍在实现中。

| 项目 | 说明 |
| --- | --- |
| 语言标准 | C++20 |
| 当前平台 | Windows 10/11 x64 |
| 渲染后端 | Vulkan（动态加载 `vulkan-1.dll`） |
| 默认外观 | Jewel Everyday（`JEWEL_DESIGN=everyday`），保留 MD3 备选 |
| 构建系统 | CMake 3.25+，MSVC x64 |
| 许可证 | 个人及非商业用途免费，商业用途需付费授权 |

## 特性

- **声明式 UI**：以 `Element` 描述界面结构，`Widget` 树负责运行时状态、布局、绘制与输入；支持属性绑定、命令与组件复用。
- **统一 SDF 渲染**：圆角矩形、椭圆、多边形、任意路径、布尔几何、SVG、描边与虚线均通过 SDF/覆盖场抗锯齿；支持解析 SDF 与路径 SDF 纹理。
- **Vulkan 渲染管线**：实例化合批、动态布局/视口、sRGB 合成、图层与离屏效果、分层窗口与 DWM 集成。
- **文本与字体**：内置 FreeType + HarfBuzz，支持字体回退、复杂脚本整形、文本布局、装饰线与 IME 输入。
- **完整控件库**：按钮、输入框、数值框、滑块、选择控件、列表、树、虚拟化行容器、导航、标签页、菜单、对话框、浮层、提示条、Snackbar 等。
- **可替换外观与模板**：设计语言包以 `JEWEL_DESIGN` 在编译期选择；默认 Everyday，可切换 MD3；控件模板、附加行为与自定义控件可扩展。
- **窗口与平台能力**：多样窗口模式、无系统标题栏的自定义标题栏、DWM 圆角/背景/边框、DPI、剪贴板、键盘与指针输入。
- **可验证性**：单元测试、Header Hygiene 检查、Golden 图像测试、性能基准与注释/风格检查。

## 快速开始

### 环境要求

- Windows 10/11 x64
- Visual Studio 2026（MSVC C++20 工具集）与 Windows SDK；仓库预设在 `CMakePresets.json` 中面向 `Visual Studio 18 2026`
- CMake 3.25 或更高版本
- Vulkan SDK：构建期需要 `dxc` 编译 HLSL 着色器；运行期需要显卡驱动提供的 `vulkan-1.dll`
- Python 3.10+（可选）：生成 API 文档、运行部分仓库检查脚本

项目已把 FreeType、HarfBuzz、Vulkan-Headers、Catch2 等第三方依赖以固定版本源码放入 `third_party/`，构建时无需额外下载。

### 配置、构建与测试

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug --output-on-failure
```

Release 构建可使用：

```powershell
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release --output-on-failure
```

日常迭代可只构建需要的目标，例如：

```powershell
cmake --build ../JewelUI-build/windows-msvc-debug --config Debug --target control_gallery
```

### 运行示例

构建完成后，示例位于 `../JewelUI-build/windows-msvc-debug/samples/Debug/`：

- `control_gallery.exe`：完整控件与框架示例图库，包含各控件交互演示，以及声明式管线、绑定、异步、动效、主题与图形材质等框架特性演示。
- `hello_world.exe`：最小窗口、自绘、文本与输入示例。
- `window_modes.exe`：窗口模式、无边框窗口与 DWM 外观示例。
- `animation_showcase.exe`、`effects_showcase.exe`：动画与渲染效果示例。
- `custom_control.exe`、`custom_button_template.exe`、`state_machine.exe`：自定义控件、模板与状态机示例。

### 切换设计语言

默认外观是 `everyday`。如需使用备选 MD3 外观，在配置时切换：

```powershell
cmake --preset windows-msvc-debug -DJEWEL_DESIGN=md3
cmake --build --preset windows-msvc-debug
```

Fluent 2 / FD2 设计语言包已在计划中，尚未实现。

## 最小示例

将 JewelUI 源码目标引入 CMake 工程：

```cmake
add_subdirectory(path/to/JewelUI)
add_executable(my_app main.cpp)
target_compile_features(my_app PRIVATE cxx_std_20)
target_link_libraries(my_app PRIVATE JewelUI::jewel)
if(MSVC)
    target_compile_options(my_app PRIVATE /utf-8)
endif()
```

```cpp
#include <jewel/ui/application.hpp>
#include <jewel/ui/window.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/command.hpp>
#include <jewel/ui/properties.hpp>

class Demo final : public jewel::Application {
    jewel::Ref<jewel::Window> main_;

    void onStart() override {
        main_ = jewel::Ref<jewel::Window>(new jewel::Window());
        main_->title("JewelUI").resize(480.0f, 320.0f);
        main_->content(jewel::Button("更改标题")
            | jewel::properties::OnCommand << [this] { main_->title("已收到点击"); });
        main_->show();
    }
};

int main(int argc, char** argv) {
    return jewel::Application::run<Demo>(argc, argv);
}
```

更多内容见 [公开 API 使用手册](docs/api/README.md) 与 `samples/`。

## 目录结构

```text
JewelUI/
├─ include/jewel/        # 唯一公开头文件根，不暴露第三方类型
├─ src/                  # 核心、图形、文本、渲染、平台、UI 与样式实现
├─ shaders/              # HLSL 着色器源码，构建期经 DXC 编译为 SPIR-V
├─ samples/              # 示例与 control_gallery 控件图库
├─ tests/                # 单元测试、Golden 图像、性能基准与头文件检查
├─ docs/                 # 设计文档、公开 API 手册与设计语言规范
├─ third_party/          # 固定版本第三方源码与许可证声明
├─ cmake/                # CMake 模块、依赖封装与着色器构建规则
└─ CMakePresets.json     # Visual Studio 2026 构建/测试预设
```

## 文档

- [设计文档总览](docs/DESIGN.md)
- [公开 API 使用手册](docs/api/README.md)
- [Jewel Everyday 设计规范](docs/design/10-jewel-everyday.md)
- [渲染器设计](docs/design/03-renderer.md)
- [UI 与控件设计](docs/design/05-ui.md)
- [开发计划与进度](docs/DEVELOPMENT_PLAN.md)
- [贡献指南](CONTRIBUTING.md)
- [第三方依赖声明](third_party/THIRD_PARTY_NOTICES.md)

## 许可证

JewelUI 采用双授权模式：

- **个人及非商业用途**：依据 [PolyForm Noncommercial License 1.0.0](LICENSE) 免费使用、修改和分发。
- **商业用途**：必须事先取得著作权人的书面商业授权并支付授权费用，详见 [COMMERCIAL-LICENSE.md](COMMERCIAL-LICENSE.md)。

该许可属于 source-available，并非 OSI 认可的开源许可证。`third_party/` 下的第三方组件仍适用其各自许可证，详见 [third_party/THIRD_PARTY_NOTICES.md](third_party/THIRD_PARTY_NOTICES.md)。
