#pragma once

/// @file
/// @brief 应用实体 `Application`、启动配置与渲染后端选择。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <exception>
#include <memory>
#include <span>
#include <string>
#include <type_traits>
#include <utility>

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/export.hpp>
#include <jewel/core/log.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/command_line.hpp>
#include <jewel/ui/templates/template_registry.hpp>

namespace jewel {

/// @brief 前向声明窗口类型。
class Window;

/// @brief 前向声明消息条服务。
class SnackbarService;

/// @brief 前向声明提示条服务。
class TooltipService;

/// @brief 渲染后端种类。
enum class RenderBackend {
    Vulkan ///< Vulkan 图形后端。
};

/// @brief 应用启动配置。
///
/// 命令行选项只填充仍处于默认值的字段，因此 `run()` 传入的值优先于内置选项，
/// `onConfigure()` 再拥有最终决定权。
struct ApplicationOptions {
    std::string appName = "JewelUI"; ///< 应用名，用于日志与默认窗口标题。
    LogLevel logLevel = LogLevel::Info; ///< 日志级别。
    RenderBackend backend = RenderBackend::Vulkan; ///< 渲染后端。
    bool enableValidation = false; ///< 是否开启校验层；仅调试构建生效，发布构建可显式开启。
    std::string preferredDevice; ///< 首选图形设备名；空表示按评分自动选择。
    std::string designName; ///< 设计包名；仅多包构建使用，空表示默认设计包。
    bool exitWhenLastWindowClosed = true; ///< 最后一个窗口关闭后是否结束应用。
};

/// @brief 应用实体：拥有平台层、渲染线程与窗口注册表。
///
/// 应用自身从不打开窗口，窗口由 `Window::show()` 创建；一个进程只应有一个实例，
/// 由 `run()` 构造并驱动。
///
/// @par 生命周期
/// 实例在 `run()` 内构造，退出时先释放窗口再销毁应用。
/// @par 线程安全
/// 仅限 UI 线程。
class JEWEL_API Application {
public:
    /// @brief 单行入口：构造并运行应用子类。
    /// @tparam TApp 应用子类，必须派生自 `Application` 且可默认构造。
    /// @param[in] argc 参数个数；0 表示由平台提供真实命令行。
    /// @param[in] argv 参数数组；`argc` 为 0 时忽略。
    /// @param[in] options 启动配置，`onConfigure()` 仍可修改。
    /// @return 正常结束、帮助或版本查询返回 0；初始化或生命周期回调失败返回 1，
    /// 命令行错误返回 2。应用也可用 `requestExit()` 指定退出码。
    template <class TApp>
    static int run(int argc = 0, char** argv = nullptr, ApplicationOptions options = {}) {
        static_assert(std::is_base_of_v<Application, TApp>,
                      "TApp must derive from jewel::Application");
        static_assert(std::is_default_constructible_v<TApp>,
                      "TApp must be default constructible");
        // 调度器持有每个控件的 UI 线程归属，因此先于应用对象创建、后于它销毁：
        // 应用仍持有的窗口会先被释放。
        Dispatcher dispatcher;
        TApp app;
        return app.execute(argc, argv, std::move(options));
    }

    /// @brief 禁止复制：应用独占平台与渲染资源。
    Application(const Application&) = delete;

    /// @brief 禁止复制赋值：应用独占平台与渲染资源。
    Application& operator=(const Application&) = delete;

    /// @brief 正在运行的应用实例。
    /// @return 当前实例的引用。
    /// @throws LogicError 没有任何应用在运行时。
    static Application& current();

    /// @brief 正在运行的应用实例，不存在时返回空。
    /// @return 当前实例的指针；没有应用运行时为 `nullptr`。
    static Application* currentOrNull();

    /// @brief 生效中的启动配置。
    /// @return 应用持有的配置。
    const ApplicationOptions& options() const;

    /// @brief 解析后的命令行。
    /// @return 应用持有的命令行对象。
    const CommandLine& commandLine() const;

    /// @brief 设置所有窗口控件树起始的主题。
    ///
    /// 新快照会推送到已打开的窗口，之后打开的窗口也使用它（设计 05 §8.2）。
    /// @param[in] theme 新主题。
    void setTheme(Theme theme);

    /// @brief 当前主题。
    /// @return 所有窗口起始的主题。
    Theme theme() const;
    /// @brief 切换明暗模式，保留强调色、对比度、密度与动效设置。
    ///
    /// `System` 需要平台主题服务，目前尚未实现。
    /// @param[in] mode 新的明暗模式。
    void setThemeMode(ThemeMode mode);

    /// @brief 应用在实例化控件时读取的模板注册表（设计 05 §7.5）。
    ///
    /// 空键表示某类型的默认模板。
    /// @return 模板注册表的引用。
    TemplateRegistry& templates();

    /// @brief 通过 `Window::show()` 创建并显示的窗口，按创建顺序排列。
    ///
    /// 返回的 `span` 在下一个窗口打开或关闭前有效。
    /// @return 窗口指针列表。
    std::span<Window* const> windows() const;

    /// @brief 当前活动窗口。
    /// @return 活动窗口指针；没有窗口时为 `nullptr`。
    Window* activeWindow() const;

    /// @brief 应用级的消息条服务。
    ///
    /// 整个应用共用一个服务实例，按窗口维护各自的队列与存留计时；窗口的帧循环会
    /// 自动推进它，调用方只需 `show()` / `dismiss()`。
    /// @return 消息条服务的引用。
    SnackbarService& snackbarService();

    /// @brief 应用级的提示条服务。
    ///
    /// 整个应用共用一个服务实例，按控件上的附加属性（`TooltipService::attach()`）
    /// 响应悬停与焦点触发，统一管理显示延迟、驻留与浮层；窗口自动把输入事件转交给它。
    /// @return 提示条服务的引用。
    TooltipService& tooltipService();

    /// @brief 请求消息循环退出；也可在 `onStart()` 中调用。
    /// @param[in] exitCode 进程退出码；多次请求时保留首个非零退出码。
    void requestExit(int exitCode = 0);

    /// @brief 是否已请求退出。
    /// @return 已请求退出时为 `true`。
    bool isExitRequested() const;

protected:
    /// @brief 构造应用实例；运行时状态由 `run()` 建立。
    Application();

    /// @brief 销毁应用实例。
    virtual ~Application();

    /// @brief 内置选项生效之后、任何初始化开始之前调用。
    ///
    /// 可注册额外命令行选项、校验并调整配置。
    /// @param[in,out] cli 已解析的命令行，可注册应用自己的选项。
    /// @param[in,out] options 启动配置，可在此修改。
    virtual void onConfigure(CommandLine& cli, ApplicationOptions& options);

    /// @brief 平台与渲染器就绪后在 UI 线程调用。
    ///
    /// 窗口应在此创建并显示。
    virtual void onStart();

    /// @brief 窗口全部关闭且渲染器停止后调用。
    virtual void onExit();

    /// @brief 应用回调抛出异常时的最后处理点。
    /// @param[in] error 逃逸出的异常。
    virtual void onUnhandledException(const std::exception& error);

private:
    int execute(int argc, char** argv, ApplicationOptions options);

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
