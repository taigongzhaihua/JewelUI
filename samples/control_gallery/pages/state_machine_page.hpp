#pragma once

#include <jewel/ui/state_machine.hpp>

#include <optional>
#include <string>

#include "../control_page.hpp"

namespace gallery {

class StateMachinePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "StateMachine",
        .group = "框架",
        .description = "用转移表声明文档审阅流程：状态、信号、守卫与进入/退出动作分离于界面。",
        .sourcePath = "samples/control_gallery/pages/state_machine_page.hpp",
    };

    explicit StateMachinePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title("状态机");
        machine_.emplace(StateMachine<Phase, Signal>::builder(Phase::Draft)
                             .label("DocumentReview")
                             .on(Phase::Draft, Signal::Submit, Phase::Review)
                             .on(Phase::Review, Signal::Approve, Phase::Published)
                             .on(Phase::Review, Signal::Reject, Phase::Rejected)
                             .on(Phase::Rejected, Signal::Revise, Phase::Draft)
                             .on(Phase::Published, Signal::Withdraw, Phase::Draft)
                             .onTransition([this](const Transition<Phase, Signal>& transition) {
                                 log_.set(std::string(phaseName(transition.from)) + "  --" +
                                          signalName(transition.signal) + "-->  " +
                                          phaseName(transition.to));
                             })
                             .build(dispatcher));
        content(exampleLayout(info, examples()));
    }

private:
    enum class Phase { Draft, Review, Published, Rejected };
    enum class Signal { Submit, Approve, Reject, Revise, Withdraw };

    static const char* phaseName(Phase phase) {
        switch (phase) {
        case Phase::Draft:
            return "Draft（草稿）";
        case Phase::Review:
            return "Review（审核中）";
        case Phase::Published:
            return "Published（已发布）";
        case Phase::Rejected:
            return "Rejected（已退回）";
        }
        return "Unknown";
    }

    static const char* signalName(Signal signal) {
        switch (signal) {
        case Signal::Submit:
            return "Submit";
        case Signal::Approve:
            return "Approve";
        case Signal::Reject:
            return "Reject";
        case Signal::Revise:
            return "Revise";
        case Signal::Withdraw:
            return "Withdraw";
        }
        return "Unknown";
    }

    std::optional<StateMachine<Phase, Signal>> machine_;
    Property<std::string> log_{"Draft（草稿）"};

    void send(Signal signal) {
        if (machine_) {
            machine_->send(signal);
        }
    }

    Element preview() {
        return Column() | Spacing << 12.0f | Children << Elements{
            Row() | Spacing << 10.0f | Children << Elements{
                Button("提交审核") | Variant << actionButtonVariant()
                    | Enabled << bind(machine_->stateProperty()).map([](Phase phase) {
                          return phase == Phase::Draft;
                      })
                    | OnCommand << [this] { send(Signal::Submit); },
                Button("通过") | Variant << actionButtonVariant()
                    | Enabled << bind(machine_->stateProperty()).map([](Phase phase) {
                          return phase == Phase::Review;
                      })
                    | OnCommand << [this] { send(Signal::Approve); },
                Button("退回修改") | Variant << subtleButtonVariant()
                    | Enabled << bind(machine_->stateProperty()).map([](Phase phase) {
                          return phase == Phase::Review;
                      })
                    | OnCommand << [this] { send(Signal::Reject); },
                Button("重新编辑") | Variant << subtleButtonVariant()
                    | Enabled << bind(machine_->stateProperty()).map([](Phase phase) {
                          return phase == Phase::Rejected;
                      })
                    | OnCommand << [this] { send(Signal::Revise); },
                Button("撤回") | Variant << subtleButtonVariant()
                    | Enabled << bind(machine_->stateProperty()).map([](Phase phase) {
                          return phase == Phase::Published;
                      })
                    | OnCommand << [this] { send(Signal::Withdraw); },
            },
            text(bind(machine_->stateProperty()).map([](Phase phase) {
                     return std::string("当前状态：") + phaseName(phase);
                 }),
                 Scale::TitleMedium),
            text(bind(log_), Scale::BodyMedium),
            TextBlock("按钮只负责 send(Signal)；能否转移、转入什么状态以及回调都由转移表决定。"
                      "无效信号不会改变状态，禁用按钮由当前状态属性绑定得到。")
                | Wrapping << TextWrapping::Wrap
                | properties::TypeScale << Scale::BodySmall,
        };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "文档审阅状态机",
                "enum class Phase { Draft, Review, Published, Rejected };\n"
                "enum class Signal { Submit, Approve, Reject, Revise, Withdraw };\n"
                "Property<std::string> log;\n"
                "auto machine = StateMachine<Phase, Signal>::builder(Phase::Draft)\n"
                "    .on(Phase::Draft, Signal::Submit, Phase::Review)\n"
                "    .on(Phase::Review, Signal::Approve, Phase::Published)\n"
                "    .on(Phase::Review, Signal::Reject, Phase::Rejected)\n"
                "    .on(Phase::Rejected, Signal::Revise, Phase::Draft)\n"
                "    .on(Phase::Published, Signal::Withdraw, Phase::Draft)\n"
                "    .onTransition([this](const auto& info) {\n"
                "        log.set(std::string(phaseName(info.from)) + \" -> \" + phaseName(info.to));\n"
                "    })\n"
                "    .build(dispatcher());\n"
                "Button(\"提交审核\") | OnCommand << [this] { machine->send(Signal::Submit); },",
                preview(),
                "状态通过 stateProperty() 暴露为可观察 Property，可直接绑定到文本与按钮 Enabled；"
                "信号在归属调度器线程排队处理，动作与观察者按确定顺序执行。"),
        };
    }
};

} // namespace gallery
