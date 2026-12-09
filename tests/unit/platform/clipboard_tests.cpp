// 剪贴板往返：写进去的文本必须原样读回来。
//
// 这是唯一会碰到真实系统剪贴板的用例，因此先保存用户当前的内容、结束后再写回去；
// 用例之间也靠它互不影响（任何中途失败都只是把用户的剪贴板换成了测试文本）。

#include <catch_amalgamated.hpp>
#include <platform/api/clipboard.hpp>

#include <string>

using jewel::platform::hasClipboardText;
using jewel::platform::readClipboardText;
using jewel::platform::writeClipboardText;

namespace {

// 用例结束时把剪贴板恢复原样，成功失败都一样。
struct ClipboardGuard {
    std::string saved = readClipboardText();

    ClipboardGuard() = default;
    ClipboardGuard(const ClipboardGuard&) = delete;
    ClipboardGuard& operator=(const ClipboardGuard&) = delete;

    ~ClipboardGuard() { writeClipboardText(saved); }
};

} // namespace

TEST_CASE("Clipboard text survives a round trip", "[clipboard]") {
    ClipboardGuard guard;
    REQUIRE(writeClipboardText("JewelUI clipboard probe"));
    CHECK(hasClipboardText());
    CHECK(readClipboardText() == "JewelUI clipboard probe");
}

TEST_CASE("Clipboard keeps non-ASCII text intact", "[clipboard]") {
    ClipboardGuard guard;
    // UTF-16 与 UTF-8 之间来回换算：中文、代理对（emoji）都不能丢。
    const std::string text = "中文与 emoji 😀 混排";
    REQUIRE(writeClipboardText(text));
    CHECK(readClipboardText() == text);
}

TEST_CASE("Writing an empty string replaces the previous content", "[clipboard]") {
    ClipboardGuard guard;
    REQUIRE(writeClipboardText("stale"));
    REQUIRE(writeClipboardText(""));
    // 空串仍然是一次写入：粘贴得到空结果，而不是上一段内容。
    CHECK(readClipboardText().empty());
}
