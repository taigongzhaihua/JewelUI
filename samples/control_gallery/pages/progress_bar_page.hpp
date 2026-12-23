#pragma once

#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ProgressBarPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ProgressBar",
        .group = "反馈",
        .description = "演示确定进度与不定进度条。",
        .sourcePath = "samples/control_gallery/pages/progress_bar_page.hpp",
    };

    explicit ProgressBarPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "确定进度",
                "ProgressBar()\n"
                "    | properties::Value << 35.0f",
                Column().spacing(12.0f).children({
                    ProgressBar()
                        | properties::Value << 35.0f
                        | properties::MinWidth << 360.0f,
                    text("已完成 35%", Scale::BodyMedium),
                }),
                "用 0..100 的数值表示确定进度。"),
            demoCase(
                "不定进度",
                "ProgressBar()\n"
                "    | properties::IsIndeterminate << true",
                Column().spacing(12.0f).children({
                    ProgressBar()
                        | properties::IsIndeterminate << true
                        | properties::MinWidth << 360.0f,
                    text("等待任务完成…", Scale::BodyMedium),
                }),
                "任务总量未知时使用循环的不定进度条。"),
        };
    }
};

} // namespace gallery
