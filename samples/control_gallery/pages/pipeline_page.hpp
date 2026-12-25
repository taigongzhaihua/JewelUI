#pragma once

#include <jewel/ui/component.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/text_box.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "../control_page.hpp"

namespace gallery {

class PipelinePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Pipeline",
        .group = "框架",
        .description = "演示不可变 Element 快照、属性管道派生、Component 重建与键控协调。",
        .sourcePath = "samples/control_gallery/pages/pipeline_page.hpp",
    };

    explicit PipelinePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title("声明式管线");
        Element body = static_cast<Element>(Body());
        content(std::move(body));
    }

private:
    class Body final : public Component {
    public:
        Body() : Component() {}
        explicit Body(Dispatcher& dispatcher) : Component(dispatcher) {}

        static TypeId typeTag() noexcept { return typeIdOf<Body>(); }
        TypeId typeId() const noexcept override { return typeTag(); }
        JEWEL_INSTANCE_FACTORY(Body)

    protected:
        Element build() override { return exampleLayout(info, examples()); }

    private:
        Property<int> clicks_{0};
        std::vector<std::string> order_{"A", "B", "C"};

        void reverseOrder() {
            setState([this] {
                std::reverse(order_.begin(), order_.end());
            });
        }

        Element derivedPreview() {
            Element base = Button("基础按钮") | Variant << "primary"
                | OnCommand << [this] { clicks_.set(clicks_.get() + 1); };
            Elements buttons{
                base,
                base | jewel::as<Button> | Text << "派生 · 弱化"
                    | Variant << subtleButtonVariant(),
                base | jewel::as<Button> | Text << "派生 · 禁用" | Enabled << false,
            };
            return Column() | Spacing << 12.0f | Children << Elements{
                Wrap() | Spacing << 12.0f | Children << std::move(buttons),
                text(bind(clicks_).map([](int count) {
                         return "同一个基础快照的点击次数：" + std::to_string(count);
                     }),
                     Scale::BodySmall),
            };
        }

        Element keyedPreview() {
            Elements rows;
            for (const std::string& id : order_) {
                rows.push_back(Row() | Spacing << 10.0f | Children << Elements{
                    text(id, Scale::LabelLarge) | MinWidth << 28.0f,
                    TextBox() | Key << id | Placeholder << ("备注 " + id)
                        | MinWidth << 220.0f | MaxWidth << 220.0f,
                });
            }
            return Column() | Spacing << 10.0f | Children << Elements{
                Row() | Spacing << 12.0f | Children << Elements{
                    Button("反转顺序") | OnCommand << [this] { reverseOrder(); },
                    text("Component 重建次数：" + std::to_string(buildVersion()),
                         Scale::BodySmall),
                },
                Column() | Spacing << 6.0f | Children << std::move(rows),
                text("先在输入框里输入内容，再点击反转：键控协调会搬移原控件，草稿不会丢。",
                     Scale::BodySmall),
            };
        }

        std::vector<DemoCase> examples() {
            return {
                demoCase(
                    "从同一快照派生多个元素",
                    "Element base = Button(\"基础按钮\") | Variant << \"primary\"\n"
                    "    | OnCommand << [this] { clicks.set(clicks.get() + 1); };\n"
                    "Elements buttons{\n"
                    "    base,\n"
                    "    base | as<Button> | Text << \"派生 · 弱化\" | Variant << \"subtle\",\n"
                    "    base | as<Button> | Text << \"派生 · 禁用\" | Enabled << false,\n"
                    "};",
                    derivedPreview(),
                    "Element 是不可变快照：base 不被修改，每个派生元素共享原属性表，只在改动处复制。"),
                demoCase(
                    "键控重排保留输入状态",
                    "class KeyedRows final : public Component {\n"
                    "    std::vector<std::string> order_{\"A\", \"B\", \"C\"};\n"
                    "    void reverseOrder() {\n"
                    "        setState([this] { std::reverse(order_.begin(), order_.end()); });\n"
                    "    }\n"
                    "protected:\n"
                    "    Element build() override {\n"
                    "        Elements rows;\n"
                    "        for (const auto& id : order_) {\n"
                    "            rows.push_back(Row() | Spacing << 8.0f | Children << Elements{\n"
                    "                TextBlock(id) | MinWidth << 28.0f,\n"
                    "                TextBox() | Key << id | Placeholder << (\"备注 \" + id),\n"
                    "            });\n"
                    "        }\n"
                    "        return Column() | Spacing << 8.0f | Children << Elements{\n"
                    "            Button(\"反转顺序\") | OnCommand << [this] { reverseOrder(); },\n"
                    "            Column() | Spacing << 6.0f | Children << std::move(rows),\n"
                    "        };\n"
                    "    }\n"
                    "};",
                    keyedPreview(),
                    "Component::setState 只记录重建请求；下一次协调按类型与 Key 复用实例，"
                    "所以反转顺序不会重建 TextBox。"),
            };
        }
    };
};

} // namespace gallery
