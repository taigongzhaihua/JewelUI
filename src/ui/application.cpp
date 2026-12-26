#include <jewel/ui/application.hpp>

#include "ui/internal.hpp"
#include "ui/render_service.hpp"

#include <jewel/ui/snackbar_service.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/window.hpp>

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/version.hpp>
#include <platform/api/platform.hpp>

#include <cctype>
#include <iostream>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace jewel {

namespace {

Application* g_current = nullptr;
detail::HostServices* g_services = nullptr;

std::optional<LogLevel> parseLogLevel(std::string_view text) {
    std::string lowered;
    lowered.reserve(text.size());
    for (const char character : text) {
        lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    if (lowered == "trace") {
        return LogLevel::Trace;
    }
    if (lowered == "debug") {
        return LogLevel::Debug;
    }
    if (lowered == "info") {
        return LogLevel::Info;
    }
    if (lowered == "warning" || lowered == "warn") {
        return LogLevel::Warning;
    }
    if (lowered == "error") {
        return LogLevel::Error;
    }
    return std::nullopt;
}

} // namespace

namespace detail {

HostServices* hostServices() { return g_services; }

void setHostServices(HostServices* services) { g_services = services; }

void notifyWindowClosed() {
    Application* application = Application::currentOrNull();
    if (application == nullptr || !application->options().exitWhenLastWindowClosed) {
        return;
    }
    if (primaryWindowCount() > 0) {
        // 浮层还开着不算"应用还有窗口"：它随归属窗口一起结束，不该把应用留在运行态。
        return;
    }
    application->requestExit(0);
}

} // namespace detail

class Application::Impl {
public:
    ApplicationOptions options;
    CommandLine commandLine;
    // 每个窗口控件树的起始主题（设计 05 §8.2）。面板可以在自己的子树覆盖它，
    // 但应用是主题切换的唯一入口。
    Theme theme = Theme::light();
    // 共享所有权：调度器唤醒回调可能被后台线程短暂持有到平台关闭之后，共享指针让它
    // 安全地变成空操作而不是悬空访问。
    std::shared_ptr<platform::IPlatform> platform;
    detail::RenderService render;
    detail::HostServices services;
    // 应用级消息条服务：在窗口之后构造、窗口关闭之后析构；窗口注册与帧循环自动推进它。
    SnackbarService snackbar;
    // 应用级提示条服务：窗口把悬停、焦点与输入事件转交过来。
    TooltipService tooltip;
    bool exitRequested = false;
    int exitCode = 0;
};

Application::Application() : impl_(std::make_unique<Impl>()) {}

Application::~Application() = default;

Application& Application::current() {
    if (g_current == nullptr) {
        throw LogicError("no Application is running");
    }
    return *g_current;
}

Application* Application::currentOrNull() { return g_current; }

const ApplicationOptions& Application::options() const { return impl_->options; }

const CommandLine& Application::commandLine() const { return impl_->commandLine; }

TemplateRegistry& Application::templates() { return defaultTemplateRegistry(); }

std::span<Window* const> Application::windows() const { return detail::openWindows(); }

Window* Application::activeWindow() const { return detail::activeWindow(); }

SnackbarService& Application::snackbarService() { return impl_->snackbar; }

TooltipService& Application::tooltipService() { return impl_->tooltip; }

void Application::setTheme(Theme theme) {
    impl_->theme = std::move(theme);
    for (Window* window : detail::openWindows()) {
        if (window != nullptr) {
            window->theme(impl_->theme);
        }
    }
}

Theme Application::theme() const { return impl_->theme; }

void Application::setThemeMode(ThemeMode mode) {
    if (mode == ThemeMode::System) {
        // The platform theme service (06) is not implemented yet, so "follow the
        // system" has no source to read. Fall back to light and say so once.
        log(LogLevel::Warning,
            "Application::setThemeMode(System) needs the platform theme service; "
            "using Light");
        impl_->theme = impl_->theme.withMode(ThemeMode::Light);
    } else {
        impl_->theme = impl_->theme.withMode(mode);
    }
    for (Window* window : detail::openWindows()) {
        if (window != nullptr) {
            window->theme(impl_->theme);
        }
    }
}

void Application::requestExit(int exitCode) {
    // Keep the first non-zero code: a later window close must not mask a failure.
    if (!impl_->exitRequested || (exitCode != 0 && impl_->exitCode == 0)) {
        impl_->exitCode = exitCode;
    }
    impl_->exitRequested = true;
    if (impl_->platform != nullptr) {
        impl_->platform->quit(exitCode);
    }
}

bool Application::isExitRequested() const { return impl_->exitRequested; }

void Application::onConfigure(CommandLine&, ApplicationOptions&) {}

void Application::onStart() {}

void Application::onExit() {}

void Application::onUnhandledException(const std::exception& error) {
    log(LogLevel::Critical, std::string("unhandled exception: ") + error.what());
}

int Application::execute(int argc, char** argv, ApplicationOptions options) {
    impl_->options = std::move(options);
    g_current = this;

    const auto finish = [](int code) {
        g_current = nullptr;
        return code;
    };

    // --- command line -------------------------------------------------------
    std::vector<std::string> arguments;
    if (argc > 0 && argv != nullptr) {
        arguments.reserve(static_cast<std::size_t>(argc));
        for (int index = 0; index < argc; ++index) {
            arguments.emplace_back(argv[index] != nullptr ? argv[index] : "");
        }
        // The C runtime derives char** argv from the ANSI code page, so non-ASCII
        // arguments arrive mangled. When the caller passed the real process
        // command line, re-read it as UTF-8 through the platform layer.
        const std::vector<std::string> native = platform::commandLineArguments();
        if (!native.empty() && !arguments.empty() && native.front() == arguments.front()) {
            arguments = native;
        }
    } else {
        arguments = platform::commandLineArguments();
    }

    CommandLine& cli = impl_->commandLine;
    cli.parse(std::move(arguments));

    // Built-in options fill in fields still at their default, so values passed to
    // run() keep priority; onConfigure() can override both.
    if (const std::optional<std::string_view> level = cli.value("--log-level")) {
        const std::optional<LogLevel> parsed = parseLogLevel(*level);
        if (!parsed.has_value()) {
            cli.fail("无效的日志级别：" + std::string(*level));
        } else if (impl_->options.logLevel == ApplicationOptions{}.logLevel) {
            impl_->options.logLevel = *parsed;
        }
    }
    if (const std::optional<std::string_view> design = cli.value("--design")) {
        if (impl_->options.designName.empty()) {
            impl_->options.designName = std::string(*design);
        }
    }

    try {
        onConfigure(cli, impl_->options);
    } catch (const std::exception& error) {
        onUnhandledException(error);
        return finish(1);
    }

    if (cli.hasError()) {
        std::cerr << impl_->options.appName << ": " << cli.errorMessage() << "\n\n"
                  << cli.helpText();
        return finish(2);
    }
    if (cli.helpRequested()) {
        std::cout << impl_->options.appName << "\n\n" << cli.helpText();
        return finish(0);
    }
    if (cli.versionRequested()) {
        std::cout << impl_->options.appName << ' ' << versionString() << '\n';
        return finish(0);
    }

    cli.finalize();
    if (cli.hasError()) {
        std::cerr << impl_->options.appName << ": " << cli.errorMessage() << "\n\n"
                  << cli.helpText();
        return finish(2);
    }

    setLogLevel(impl_->options.logLevel);
    if (!impl_->options.designName.empty() &&
        impl_->options.designName != std::string(JEWEL_DESIGN_NAME)) {
        log(LogLevel::Warning, "design '" + impl_->options.designName +
                                   "' requested but this build ships '" + JEWEL_DESIGN_NAME +
                                   "' (multi-pack builds switch at run time)");
    }

    // --- platform -----------------------------------------------------------
    impl_->platform = platform::createPlatform();
    if (impl_->platform == nullptr) {
        log(LogLevel::Critical, "no platform backend is available");
        return finish(1);
    }
    if (const Result<void> initialized = impl_->platform->initialize({}); !initialized) {
        log(LogLevel::Critical, initialized.error().message);
        impl_->platform.reset();
        return finish(1);
    }

    // --- renderer -----------------------------------------------------------
    render::DeviceDesc device;
    device.applicationName = impl_->options.appName;
    device.enableValidation = impl_->options.enableValidation || render::kDefaultValidation;
    device.preferredDevice = impl_->options.preferredDevice;
    if (const Result<void> started = impl_->render.start(device); !started) {
        log(LogLevel::Critical, started.error().message);
        impl_->platform->shutdown();
        impl_->platform.reset();
        return finish(1);
    }

    impl_->services.platform = impl_->platform.get();
    impl_->services.render = &impl_->render;
    impl_->services.tooltips = &impl_->tooltip;
    detail::setHostServices(&impl_->services);

    // 跨线程的 `Dispatcher::post`（后台工作回投、绑定刷新、状态机切换）靠消息循环的
    // 唤醒消息立即被抽取，而不是等下一次输入或定时器把消息泵叫醒。
    if (Dispatcher* dispatcher = Dispatcher::tryCurrent(); dispatcher != nullptr) {
        std::shared_ptr<platform::IPlatform> platform = impl_->platform;
        dispatcher->setWakeHandler([platform] { platform->wake(); });
    }

    log(LogLevel::Info, std::string("JewelUI ") + std::string(versionString()) + " started");

    // --- application --------------------------------------------------------
    try {
        onStart();
    } catch (const std::exception& error) {
        onUnhandledException(error);
        impl_->exitRequested = true;
        impl_->exitCode = 1;
    }

    if (!impl_->exitRequested) {
        if (detail::openWindows().empty()) {
            log(LogLevel::Warning,
                "the application showed no window; exiting instead of waiting for one");
        } else {
            // 每条消息派发返回之后执行界面收尾：事件回调里关掉的窗口要等原生消息处理
            // 退出调用栈之后才能销毁；随后抽取调度器队列并让属性变化刷新到窗口。
            impl_->platform->setMessageDispatchHook([] {
                detail::runDeferredUiTasks();
                detail::pumpDispatcherTasks();
            });
            impl_->platform->runMessageLoop();
            impl_->platform->setMessageDispatchHook({});
        }
    }

    // --- shutdown -----------------------------------------------------------
    const std::vector<Window*> remaining(detail::openWindows().begin(),
                                        detail::openWindows().end());
    for (Window* window : remaining) {
        window->close();
    }
    // 平台即将关闭：先摘掉唤醒回调，避免残留后台线程的投递再进入平台对象。
    if (Dispatcher* dispatcher = Dispatcher::tryCurrent(); dispatcher != nullptr) {
        dispatcher->setWakeHandler({});
    }
    detail::setHostServices(nullptr);
    impl_->render.stop();
    impl_->platform->shutdown();
    impl_->platform.reset();

    try {
        onExit();
    } catch (const std::exception& error) {
        onUnhandledException(error);
        impl_->exitCode = 1;
    }

    log(LogLevel::Info, "JewelUI stopped");
    return finish(impl_->exitCode);
}

} // namespace jewel
