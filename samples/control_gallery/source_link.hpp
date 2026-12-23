#pragma once

#include <string>
#include <string_view>

namespace gallery {

inline std::string githubSourceUrl(std::string_view path) {
    return "https://github.com/taigongzhaihua/JewelUI/blob/main/" + std::string(path);
}

void openExternalUrl(const std::string& url);

bool copyExampleCode(const std::string& code);

} // namespace gallery
