#pragma once

#include "../control_page.hpp"

namespace gallery {

class SettingsPage final : public jewel::Page {
public:
    explicit SettingsPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key("Settings");
        title("设置");
        content(ScrollViewer()
                    | HorizontalScrollBarVisibility << (ScrollBarVisibility::Disabled)
                    | Content << (Column()
                                 | Spacing << (16.0f)
                                 | Padding << (Thickness::all(24.0f))
                                 | Children << Elements{
                                     text("外观", Scale::HeadlineMedium),
                                     text(std::string("当前设计语言包：") +
                                              (everydayDesign() ? "JewelUI Everyday（默认）"
                                                                : "MD3（备选）"),
                                          Scale::BodyMedium),
                                     text("主题", Scale::TitleMedium),
                                     Row()
                                         | Spacing << (8.0f)
                                         | Children << Elements{
                                             action("浅色主题",
                                                    [this] {
                                                        Theme next = Application::current()
                                                                         .theme()
                                                                         .withMode(ThemeMode::Light);
                                                        this->dispatcher().post([next] {
                                                            applyGalleryTheme(next);
                                                        });
                                                    }),
                                             action("深色主题",
                                                    [this] {
                                                        Theme next = Application::current()
                                                                         .theme()
                                                                         .withMode(ThemeMode::Dark);
                                                        this->dispatcher().post([next] {
                                                            applyGalleryTheme(next);
                                                        });
                                                    }),
                                         },
                                     text("主题切换会重建图库外壳与当前页，让标题栏、侧栏和页面静态色值一起刷新。"
                                          "设置项固定在图库侧栏底部，不会随示例目录一起滚动。",
                                          Scale::BodyMedium),
                                 }));
    }
};

} // namespace gallery
