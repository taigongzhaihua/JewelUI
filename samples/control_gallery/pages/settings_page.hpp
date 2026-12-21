#pragma once

#include "../control_page.hpp"

namespace gallery {

class SettingsPage final : public Page {
public:
    explicit SettingsPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key("Settings");
        title("设置");
        content(ScrollViewer()
                    .horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
                    .content(Column()
                                 .spacing(16.0f)
                                 .padding(Thickness::all(24.0f))
                                 .children({
                                     text("外观", Scale::HeadlineMedium),
                                     text(std::string("当前设计语言包：") +
                                              (everydayDesign() ? "JewelUI Everyday（默认）"
                                                                : "MD3（备选）"),
                                          Scale::BodyMedium),
                                     text("主题", Scale::TitleMedium),
                                     Row()
                                         .spacing(8.0f)
                                         .children({
                                             action("浅色主题",
                                                    [] {
                                                        Application::current().setTheme(
                                                            Theme::light());
                                                    }),
                                             action("深色主题",
                                                    [] {
                                                        Application::current().setTheme(
                                                            Theme::dark());
                                                    }),
                                         }),
                                     text("主题切换会立即应用到图库的全部页面。设置项固定在图库侧栏底部，"
                                          "不会随控件目录一起滚动。",
                                          Scale::BodyMedium),
                                 })));
    }
};

} // namespace gallery
