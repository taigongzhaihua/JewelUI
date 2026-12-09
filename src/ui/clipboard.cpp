#include "ui/clipboard.hpp"

#include <platform/api/clipboard.hpp>

#include <utility>

namespace jewel::detail {

namespace {

// 测试替换实现；两个都为空时走平台剪贴板。
std::function<std::string()>& readOverride() {
    static std::function<std::string()> read;
    return read;
}

std::function<bool(std::string_view)>& writeOverride() {
    static std::function<bool(std::string_view)> write;
    return write;
}

} // namespace

std::string clipboardText() {
    if (auto& read = readOverride()) {
        return read();
    }
    return platform::readClipboardText();
}

bool setClipboardText(std::string_view text) {
    if (auto& write = writeOverride()) {
        return write(text);
    }
    return platform::writeClipboardText(text);
}

void setClipboardForTesting(std::function<std::string()> read,
                            std::function<bool(std::string_view)> write) {
    readOverride() = std::move(read);
    writeOverride() = std::move(write);
}

} // namespace jewel::detail
