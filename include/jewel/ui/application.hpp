#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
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

class Window;

enum class RenderBackend { Vulkan };

/// Startup configuration. Command line options fill in the fields that are still
/// at their default, so values passed to run() win over the built-in options;
/// onConfigure() then has the final word.
struct ApplicationOptions {
    std::string appName = "JewelUI";
    LogLevel logLevel = LogLevel::Info;
    RenderBackend backend = RenderBackend::Vulkan;
    /// Only honoured in debug builds; a release build can still opt in.
    bool enableValidation = false;
    std::string preferredDevice;  // empty selects by score
    std::string designName;       // multi-pack builds only
    bool exitWhenLastWindowClosed = true;
};

/// The application entity: owns the platform, the render thread and the window
/// registry. It never opens windows itself - Window::show() does that.
class JEWEL_API Application {
public:
    /// One-line entry point: `return jewel::Application::run<MyApp>(argc, argv);`.
    /// Without arguments the platform supplies the real command line.
    template <class TApp>
    static int run(int argc = 0, char** argv = nullptr, ApplicationOptions options = {}) {
        static_assert(std::is_base_of_v<Application, TApp>,
                      "TApp must derive from jewel::Application");
        static_assert(std::is_default_constructible_v<TApp>,
                      "TApp must be default constructible");
        // The dispatcher owns the UI thread affiliation of every widget, so it is
        // created before the application object and destroyed after it: windows the
        // application still holds are released first.
        Dispatcher dispatcher;
        TApp app;
        return app.execute(argc, argv, std::move(options));
    }

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    /// Throws LogicError when no application is running.
    static Application& current();
    static Application* currentOrNull();

    const ApplicationOptions& options() const;
    const CommandLine& commandLine() const;

    /// Theme every window's tree starts from. Setting it pushes the new snapshot to
    /// all open windows and to windows opened later (design 05 §8.2).
    void setTheme(Theme theme);
    Theme theme() const;
    /// Switches light/dark while keeping accent, contrast, density and motion.
    /// `System` needs the platform theme service, which is not implemented yet.
    void setThemeMode(ThemeMode mode);

    /// Windows created and shown through Window::show(), in creation order.
    /// The span is valid until the next window opens or closes.
    /// Template registry every window of this application reads when it instantiates
    /// a control (design 05 §7.5). The empty key is a type's default template.
    TemplateRegistry& templates();

    std::span<Window* const> windows() const;
    Window* activeWindow() const;

    /// Asks the message loop to stop; safe to call from onStart() as well.
    void requestExit(int exitCode = 0);
    bool isExitRequested() const;

protected:
    Application();
    virtual ~Application();

    /// Runs after the built-in options were applied and before anything is
    /// initialised: register extra options, validate them, adjust the options.
    virtual void onConfigure(CommandLine& cli, ApplicationOptions& options);
    /// Runs on the UI thread once the platform and the renderer are ready.
    /// Create and show windows here.
    virtual void onStart();
    /// Runs after the windows are gone and the renderer stopped.
    virtual void onExit();
    /// Final stop for exceptions escaping the application callbacks.
    virtual void onUnhandledException(const std::exception& error);

private:
    int execute(int argc, char** argv, ApplicationOptions options);

    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
