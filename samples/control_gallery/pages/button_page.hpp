#pragma once

#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Button",
        .group = "按钮",
        .description = "演示按钮点击命令、外观变体与禁用状态；每个预览都与下方代码对应。",
        .sourcePath = "samples/control_gallery/pages/button_page.hpp",
    };

    explicit ButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<int> clicks{0};

    Element clickButton(const char* label, const char* variant) {
        using namespace jewel::properties;
        return Button(label) | Variant << variant
            | OnCommand << [this] { clicks.set(clicks.get() + 1); };
    }

    std::vector<DemoCase> examples() {
        std::vector<Element> variants;
        std::string variantsCode;
        if (everydayDesign()) {
            variants = {
                Element(Button("标准")),
                Element(Button("主要").variant("primary")),
                Element(Button("弱化").variant("subtle")),
                Element(Button("描边").variant("outline")),
                Element(Button("危险").variant("danger")),
            };
            variantsCode = "Row().spacing(12.0f).children({\n"
                           "    Button(\"标准\"),\n"
                           "    Button(\"主要\").variant(\"primary\"),\n"
                           "    Button(\"弱化\").variant(\"subtle\"),\n"
                           "    Button(\"描边\").variant(\"outline\"),\n"
                           "    Button(\"危险\").variant(\"danger\"),\n"
                           "})";
        } else {
            variants = {
                Element(Button("确定").variant("filled")),
                Element(Button("色调").variant("tonal")),
                Element(Button("轮廓").variant("outlined")),
                Element(Button("文字").variant("text")),
                Element(Button("抬升").variant("elevated")),
            };
            variantsCode = "Row().spacing(12.0f).children({\n"
                           "    Button(\"确定\").variant(\"filled\"),\n"
                           "    Button(\"色调\").variant(\"tonal\"),\n"
                           "    Button(\"轮廓\").variant(\"outlined\"),\n"
                           "    Button(\"文字\").variant(\"text\"),\n"
                           "    Button(\"抬升\").variant(\"elevated\"),\n"
                           "})";
        }
        return {
            demoCase(
                "点击命令",
                "using namespace jewel::properties;\n"
                "Button(\"点我 +1\")\n"
                "    | Variant << \"" + std::string(everydayDesign() ? "primary" : "tonal") + "\"\n"
                "    | OnCommand << [this] { clicks.set(clicks.get() + 1); }",
                Column().spacing(12.0f).children({
                    Row().children(
                        {clickButton("点我 +1", everydayDesign() ? "primary" : "tonal")}),
                    text(bind(clicks).map([](int count) {
                        return "已点击 " + std::to_string(count) + " 次";
                    })),
                }),
                "点击按钮执行命令并更新绑定状态。"),
            demoCase("外观变体", std::move(variantsCode),
                     Row().spacing(12.0f).children(std::move(variants)),
                     "同一控件通过 variant 切换不同的视觉强调级别。"),
            demoCase("禁用状态", "Element(Button(\"不可用\").enabled(false))",
                     Row().spacing(12.0f).children({Element(Button("不可用").enabled(false))}),
                     "禁用后不响应指针与键盘输入，也不进入焦点链。"),
        };
    }
};

} // namespace gallery
