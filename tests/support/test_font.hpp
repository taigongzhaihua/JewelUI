#pragma once

// 文本与绘制测试光栅化所用的系统字体路径：字形断言因此采样真实轮廓，
// 而不是平台任选的字体面。
// 返回空表示本机没有该字体，相关用例应跳过。

#include <filesystem>
#include <string>

namespace jewel::test {

inline std::string testFontPath() {
    const std::filesystem::path path = std::filesystem::path("C:/Windows/Fonts") / "segoeui.ttf";
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return {};
    }
    return path.string();
}

} // namespace jewel::test
