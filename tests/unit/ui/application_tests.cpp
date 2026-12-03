#include <catch_amalgamated.hpp>

#include <jewel/ui/application.hpp>
#include <jewel/ui/window.hpp>

#include <memory>
#include <string>
#include <vector>

namespace {

using jewel::Application;
using jewel::ApplicationOptions;
using jewel::CommandLine;
using jewel::LogLevel;

std::vector<std::string> arguments(std::initializer_list<std::string> values) {
    std::vector<std::string> result{"app.exe"};
    result.insert(result.end(), values.begin(), values.end());
    return result;
}

// 用合成参数运行 `Application::run`。
template <class TApp>
int runWith(std::vector<std::string> arguments_, ApplicationOptions options = {}) {
    std::vector<char*> argv;
    argv.reserve(arguments_.size());
    for (std::string& argument : arguments_) {
        argv.push_back(argument.data());
    }
    return Application::run<TApp>(static_cast<int>(argv.size()), argv.data(), std::move(options));
}

struct ConfigureProbe final : Application {
    static inline int configureCalls = 0;
    static inline std::string greeting;
    static inline std::vector<std::string> positionals;

protected:
    void onConfigure(CommandLine& cli, ApplicationOptions& options) override {
        ++configureCalls;
        cli.addOption({.name = "--greet", .valueName = "text"});
        if (const auto value = cli.value("--greet")) {
            greeting = std::string(*value);
        }
        positionals.assign(cli.positionals().begin(), cli.positionals().end());
        options.logLevel = LogLevel::Error;
    }

    void onStart() override { Application::current().requestExit(0); }
};

struct WindowProbe final : Application {
    static inline bool windowShown = false;
    static inline bool windowClosed = false;
    static inline bool rendererUnavailable = false;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        options.logLevel = LogLevel::Error;
    }

    void onStart() override {
        window_ = jewel::Ref<jewel::Window>(new jewel::Window());
        try {
            window_->show();
            windowShown = window_->isVisible() && !window_->isClosed();
            CHECK(Application::current().windows().size() == 1);
            CHECK(Application::current().activeWindow() == window_.get());
        } catch (const std::exception&) {
            rendererUnavailable = true;
        }
        Application::current().requestExit(0);
    }

    void onExit() override {
        if (window_) {
            windowClosed = window_->isClosed();
        }
    }

private:
    jewel::Ref<jewel::Window> window_;
};

struct LevelProbe final : Application {
    static inline LogLevel observed = LogLevel::Info;

protected:
    void onConfigure(CommandLine&, ApplicationOptions& options) override {
        observed = options.logLevel;
    }

    void onStart() override { Application::current().requestExit(0); }
};

} // namespace

TEST_CASE("run() rejects unknown options with a usage error", "[application]") {
    CHECK(runWith<ConfigureProbe>(arguments({"--nope"})) == 2);
    CHECK(Application::currentOrNull() == nullptr);
}

TEST_CASE("--help and --version exit successfully without starting", "[application]") {
    ConfigureProbe::configureCalls = 0;

    CHECK(runWith<ConfigureProbe>(arguments({"--help"})) == 0);
    // `onConfigure` 先执行，应用选项因此出现在帮助文本中。
    CHECK(ConfigureProbe::configureCalls == 1);

    CHECK(runWith<ConfigureProbe>(arguments({"--version"})) == 0);
}

TEST_CASE("onConfigure sees the parsed command line", "[application]") {
    ConfigureProbe::greeting.clear();
    ConfigureProbe::positionals.clear();

    CHECK(runWith<ConfigureProbe>(arguments({"alpha", "--greet", "hi"})) == 0);
    CHECK(ConfigureProbe::greeting == "hi");
    REQUIRE(ConfigureProbe::positionals.size() == 1);
    CHECK(ConfigureProbe::positionals[0] == "alpha");
}

TEST_CASE("Built-in options fill in defaults only", "[application]") {
    LevelProbe::observed = LogLevel::Info;
    CHECK(runWith<LevelProbe>(arguments({"--log-level", "debug"})) == 0);
    CHECK(LevelProbe::observed == LogLevel::Debug);

    // 传给 `run()` 的值不算默认值，内置选项因此不会覆盖它。
    ApplicationOptions explicitLevel;
    explicitLevel.logLevel = LogLevel::Warning;
    CHECK(runWith<LevelProbe>(arguments({"--log-level", "debug"}), explicitLevel) == 0);
    CHECK(LevelProbe::observed == LogLevel::Warning);

    CHECK(runWith<LevelProbe>(arguments({"--log-level", "nonsense"})) == 2);
}

TEST_CASE("Window::show opens a presenting window", "[application][window]") {
    WindowProbe::windowShown = false;
    WindowProbe::windowClosed = false;
    WindowProbe::rendererUnavailable = false;

    const int code = runWith<WindowProbe>(arguments({}));
    if (WindowProbe::rendererUnavailable) {
        WARN("no render backend is available in this session");
        return;
    }
    CHECK(code == 0);
    CHECK(WindowProbe::windowShown);
    CHECK(WindowProbe::windowClosed);
    CHECK(Application::currentOrNull() == nullptr);
}

namespace {
template <class T>
concept OpensWindows = requires(T& app) { app.showWindow(); };
} // namespace

TEST_CASE("Application has no API that opens windows", "[application]") {
    // 只有 `Window::show()` 能打开窗口；应用只是接管它。
    static_assert(!OpensWindows<Application>);
    static_assert(!OpensWindows<jewel::Window>);
}
