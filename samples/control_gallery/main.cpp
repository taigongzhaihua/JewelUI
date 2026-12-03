// Every control the framework ships, declared as an Element tree (design 05 §2.2, §7).
//
// The page itself lives in `gallery_page.hpp` so the golden render test mounts exactly
// the same tree. This file is only the application shell: a Component owns the state,
// rebuilds declaratively through setState, and the window hosts it.
//
// Run with --dark for the dark theme.

#include "gallery_page.hpp"

#include <jewel/jewel.hpp>
#include <jewel/ui/component.hpp>

#include <string>

class GalleryPage final : public jewel::Component {
public:
    explicit GalleryPage(jewel::Dispatcher& dispatcher) : Component(dispatcher) {
        state_.onClick = [this] {
            setState([this] { ++state_.clicks; });
        };
        state_.onToggle = [this] {
            // `on` was already written by the two-way binding; a rebuild refreshes the
            // label that reads it.
            setState([] {});
        };
    }

    jewel::TypeId typeId() const noexcept override { return typeIdOf<GalleryPage>(); }

protected:
    jewel::Element build() override { return gallery::buildPage(state_); }

private:
    gallery::State state_;
};

class GalleryApp final : public jewel::Application {
protected:
    void onConfigure(jewel::CommandLine& cli, jewel::ApplicationOptions& options) override {
        cli.setUsage("[选项]");
        cli.addOption({.name = "--dark", .help = "深色主题"});
        dark_ = cli.has("--dark");
        options.appName = "control_gallery";
    }

    void onStart() override {
        if (dark_) {
            setTheme(jewel::Theme::dark());
        }

        page_ = jewel::Ref<GalleryPage>(new GalleryPage(jewel::Dispatcher::current()));
        window_ = jewel::Ref<jewel::Window>(
            new jewel::Window(jewel::WindowOptions{.title = "JewelUI 控件预览",
                                                   .width = 640.0f,
                                                   .height = 780.0f}));
        window_->content(page_);
        window_->show();
        jewel::log(jewel::LogLevel::Info, "gallery shown; close it to exit");
    }

private:
    bool dark_ = false;
    jewel::Ref<jewel::Window> window_;
    jewel::Ref<GalleryPage> page_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<GalleryApp>(argc, argv);
}