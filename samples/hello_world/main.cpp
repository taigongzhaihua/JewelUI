#include <jewel/jewel.hpp>

#include <memory>
#include <string>

/// The smallest meaningful application: describe a window, show it, exit when it
/// closes. main() stays a single line.
class HelloApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[文件]");
        cli.addOption({.name = "--title", .valueName = "text", .help = "窗口标题"});
        if (const auto title = cli.value("--title")) {
            windowOptions_.title = std::string(*title);
        }
        options.appName = "hello_world";
    }

    void onStart() override {
        window_ = jewel::Ref<jewel::Window>(new jewel::Window(windowOptions_));
        window_->show();
        jewel::log(jewel::LogLevel::Info, "window shown; close it to exit");
    }

private:
    jewel::WindowOptions windowOptions_;
    jewel::Ref<jewel::Window> window_;
};

int main(int argc, char* argv[]) { return jewel::Application::run<HelloApp>(argc, argv); }
