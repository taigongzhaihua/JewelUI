#pragma once

/// @file
/// @brief 原生窗口与呈现，以及作为控件树根参与布局的 `Window`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/content_control.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/window_options.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace jewel {

/// @brief 前向声明应用类型。
class Application;

/// @brief 原生窗口加呈现，同时是控件树中的一个控件。
///
/// `Window` 是自身控件树的根：它是 `ContentControl`，因此拥有视觉属性、参与布局与
/// 命中测试，并在显示后把内容（元素或现成控件）承载为唯一子节点。构造只记录配置；
/// `show()` 才创建原生窗口、表面与交换链，挂载内容并开始呈现。
///
/// `isVisible()` 报告原生窗口是否可见；控件层的可见标志由
/// `Widget::isVisible()`/`Widget::visible()` 控制，它隐藏内容但不隐藏窗口。
///
/// @par 生命周期
/// 由 `Ref<Window>` 或调用方持有；`close()` 之后原生资源立即释放，无法再次显示。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Window : public ContentControl {
public:
    /// @brief 记录窗口配置。
    ///
    /// 需要调用线程上存在调度器，因此必须在 `Application::run()` 内构造
    /// （通常是 `onStart()`）。
    /// @param[in] options 窗口配置。
    explicit Window(WindowOptions options = {});

    /// @brief 以显式调度器记录窗口配置，供自建 UI 循环的宿主使用。
    /// @param[in] options 窗口配置。
    /// @param[in] dispatcher 承载窗口的调度器。
    Window(WindowOptions options, Dispatcher& dispatcher);

    /// @brief 销毁窗口并释放原生资源。
    ~Window() override;

    /// @brief 禁止复制：窗口独占原生与 GPU 资源。
    Window(const Window&) = delete;

    /// @brief 禁止复制赋值：窗口独占原生与 GPU 资源。
    Window& operator=(const Window&) = delete;

    /// @brief 创建并呈现窗口。
    ///
    /// 以配置的尺寸打开；对已可见的窗口再次调用只是重新显示。
    /// @return 自身引用，便于链式调用。
    /// @throws jewel::Error 平台或渲染器无法创建窗口时。
    Window& show();

    /// @brief 隐藏窗口，但保留原生窗口与 GPU 资源。
    void hide();

    /// @brief 销毁原生窗口及其 GPU 资源。
    ///
    /// 已关闭的窗口无法再次显示。
    void close();

    /// @brief 原生窗口是否在屏幕上。
    /// @return 已显示且未关闭时为 `true`。
    bool isVisible() const;

    /// @brief 窗口是否已关闭。
    /// @return 原生窗口已销毁时为 `true`。
    bool isClosed() const;

    /// @brief 窗口是否为活动窗口。
    /// @return 拥有输入焦点时为 `true`。
    bool isActive() const;

    /// @brief 设置窗口标题。
    /// @param[in] value 新标题。
    /// @return 自身引用，便于链式调用。
    Window& title(std::string value);

    /// @brief 当前窗口标题。
    /// @return 标题的引用。
    const std::string& title() const;

    /// @brief 调整客户区尺寸。
    /// @param[in] width 客户区宽度，单位 DIP。
    /// @param[in] height 客户区高度，单位 DIP。
    /// @return 自身引用，便于链式调用。
    Window& resize(float width, float height);

    /// @brief 客户区宽度。
    /// @return 宽度，单位 DIP。
    float width() const;

    /// @brief 客户区高度。
    /// @return 高度，单位 DIP。
    float height() const;

    /// @brief 窗口的类型标识。
    /// @return `Window` 的类型标识。
    TypeId typeId() const noexcept override;

protected:
    /// @brief 内容变化后立即挂载。
    ///
    /// 窗口一旦拥有表面就马上挂载内容，无需等待下一趟协调。
    void onContentChanged() override;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
