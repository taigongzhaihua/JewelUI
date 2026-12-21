// 只引用一枚图标，确认其他内置图标没有随静态库一起进入最终可执行文件。

#include <jewel/style/standard_icons.hpp>

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

// 测试自身也会被读入，签名必须以编码形式存放，避免它自己成为命中的字符串。
std::string decode(const unsigned char* bytes, std::size_t size) {
    std::string value;
    value.reserve(size);
    for (std::size_t index = 0; index < size; ++index) {
        value.push_back(static_cast<char>(bytes[index] ^ 0x5AU));
    }
    return value;
}

constexpr std::array<unsigned char, 13> kUsedEncoded{0x17, 0x63, 0x7A, 0x6B, 0x6E, 0x7A,
                                                     0x6E, 0x7A, 0x63, 0x36, 0x6F, 0x77, 0x6F};
constexpr std::array<unsigned char, 23> kUnusedEncoded{
    0x17, 0x6B, 0x6F, 0x74, 0x68, 0x7A, 0x69, 0x3B, 0x68, 0x7A, 0x68, 0x7A,
    0x6A, 0x7A, 0x6A, 0x7A, 0x6B, 0x7A, 0x6B, 0x74, 0x6E, 0x74, 0x6C};

} // namespace

int main(int argc, char** argv) {
    const jewel::SvgDocument used =
        jewel::style::standardIcon<jewel::style::StandardIcon::Undo>();
    if (used.isEmpty()) {
        std::fputs("used icon failed to parse\n", stderr);
        return 1;
    }
    if (argc == 0) {
        std::fputs("missing executable path\n", stderr);
        return 2;
    }
    const std::filesystem::path executable = std::filesystem::absolute(argv[0]);
    std::ifstream file(executable, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(file)),
                             std::istreambuf_iterator<char>());
    if (bytes.empty()) {
        std::fputs("unable to read executable\n", stderr);
        return 3;
    }
    const std::string usedSignature = decode(kUsedEncoded.data(), kUsedEncoded.size());
    const std::string unusedSignature =
        decode(kUnusedEncoded.data(), kUnusedEncoded.size());
    if (bytes.find(usedSignature) == std::string::npos) {
        std::fputs("used icon signature is missing\n", stderr);
        return 4;
    }
    if (bytes.find(unusedSignature) != std::string::npos) {
        std::fputs("unused icon was linked into the executable\n", stderr);
        return 5;
    }
    return 0;
}
