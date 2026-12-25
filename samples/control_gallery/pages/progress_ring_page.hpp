#pragma once

#include <jewel/ui/controls/progress_ring.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ProgressRingPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "ProgressRing",
        .group = "反馈",
        .description = "演示确定进度与不定进度圆环。",
        .sourcePath = "samples/control_gallery/pages/progress_ring_page.hpp",
    };

    explicit ProgressRingPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "确定进度",
                "ProgressRing()\n"
                "    | Value << 70.0f",
                Row() | Spacing << (16.0f) | Children << Elements{
                    ProgressRing() | Value << 70.0f,
                    text("已完成 70%", Scale::BodyMedium),
                },
                "用圆环展示确定进度。"),
            demoCase(
                "不定进度",
                "ProgressRing()\n"
                "    | IsIndeterminate << true",
                Row() | Spacing << (16.0f) | Children << Elements{
                    ProgressRing()
                        | IsIndeterminate << true,
                    text("等待任务完成…", Scale::BodyMedium),
                },
                "总量未知时使用循环圆环。"),
        };
    }
};

} // namespace gallery
