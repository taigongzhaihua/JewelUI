#include <jewel/ui/command_line.hpp>

#include <algorithm>
#include <cctype>
#include <map>
#include <utility>

namespace jewel {

namespace {

constexpr std::string_view kIndent = "  ";

bool looksLikeOption(const std::string& text) {
    if (text.size() < 2 || text.front() != '-') {
        return false;
    }
    // A negative number is a positional, not an option.
    return !std::isdigit(static_cast<unsigned char>(text[1]));
}

std::string formatOption(const CommandLineOption& option) {
    std::string text = option.name;
    if (!option.valueName.empty()) {
        text += " <" + option.valueName + ">";
    }
    return text;
}

} // namespace

class CommandLine::Impl {
public:
    struct Token {
        std::string text;
        bool isOption = false;
        std::string name;
        std::string inlineValue;
        bool hasInlineValue = false;
        bool claimed = false;  // taken as another option's value
        std::string value;
        bool hasValue = false;
    };

    Impl() {
        // Built-ins are registered first so help lists them ahead of app options
        // and so their values can be claimed while parsing.
        options.emplace_back(CommandLineOption{"-h", {}, "显示帮助并退出"});
        options.emplace_back(CommandLineOption{"--help", {}, "显示帮助并退出"});
        options.emplace_back(CommandLineOption{"-v", {}, "显示版本并退出"});
        options.emplace_back(CommandLineOption{"--version", {}, "显示版本并退出"});
        options.emplace_back(CommandLineOption{"--design", "name", "选择设计语言（多风格包构建）"});
        options.emplace_back(
            CommandLineOption{"--log-level", "level", "日志级别：trace/debug/info/warning/error"});
    }

    void resolve();

    std::vector<std::string> arguments;
    std::vector<Token> tokens;
    std::vector<CommandLineOption> options;
    std::map<std::string, std::vector<std::string>> values;
    std::vector<std::string> positionals;
    std::vector<std::string> unknown;
    std::string usage;
    std::string error;
    bool afterTerminator = false;
};

void CommandLine::Impl::resolve() {
    for (Token& token : tokens) {
        token.claimed = false;
        token.hasValue = false;
        token.value.clear();
    }
    values.clear();

    for (const CommandLineOption& option : options) {
        for (std::size_t index = 0; index < tokens.size(); ++index) {
            Token& token = tokens[index];
            if (!token.isOption || token.name != option.name) {
                continue;
            }
            if (token.hasInlineValue) {
                token.value = token.inlineValue;
                token.hasValue = true;
            } else if (!option.valueName.empty() && index + 1 < tokens.size()) {
                Token& next = tokens[index + 1];
                if (!next.isOption && !next.claimed) {
                    next.claimed = true;
                    token.value = next.text;
                    token.hasValue = true;
                }
            }
            if (token.hasValue) {
                values[token.name].push_back(token.value);
            }
        }
    }

    positionals.clear();
    for (const Token& token : tokens) {
        if (!token.isOption && !token.claimed) {
            positionals.push_back(token.text);
        }
    }

    unknown.clear();
    for (const Token& token : tokens) {
        if (!token.isOption) {
            continue;
        }
        const bool registered = std::any_of(
            options.begin(), options.end(),
            [&token](const CommandLineOption& option) { return option.name == token.name; });
        if (!registered && std::find(unknown.begin(), unknown.end(), token.name) == unknown.end()) {
            unknown.push_back(token.name);
        }
    }
}

CommandLine::CommandLine() : impl_(std::make_unique<Impl>()) {}

CommandLine::~CommandLine() = default;

std::string_view CommandLine::programName() const {
    return impl_->arguments.empty() ? std::string_view{} : std::string_view{impl_->arguments.front()};
}

std::span<const std::string> CommandLine::args() const { return impl_->arguments; }

std::span<const std::string> CommandLine::positionals() const { return impl_->positionals; }

bool CommandLine::has(std::string_view option) const {
    return std::any_of(impl_->tokens.begin(), impl_->tokens.end(),
                       [option](const Impl::Token& token) {
                           return token.isOption && token.name == option;
                       });
}

std::optional<std::string_view> CommandLine::value(std::string_view option) const {
    const auto found = impl_->values.find(std::string(option));
    if (found == impl_->values.end() || found->second.empty()) {
        return std::nullopt;
    }
    return std::string_view{found->second.front()};
}

std::span<const std::string> CommandLine::values(std::string_view option) const {
    const auto found = impl_->values.find(std::string(option));
    if (found == impl_->values.end()) {
        return {};
    }
    return found->second;
}

void CommandLine::addOption(CommandLineOption option) {
    impl_->options.push_back(std::move(option));
    impl_->resolve();
}

void CommandLine::setUsage(std::string_view usage) { impl_->usage = std::string(usage); }

void CommandLine::fail(std::string message) {
    if (impl_->error.empty()) {
        impl_->error = std::move(message);
    }
}

void CommandLine::parse(std::vector<std::string> arguments) {
    impl_->arguments = std::move(arguments);
    impl_->tokens.clear();
    impl_->afterTerminator = false;

    for (std::size_t index = 0; index < impl_->arguments.size(); ++index) {
        const std::string& text = impl_->arguments[index];
        if (index == 0) {
            // Program name: kept in arguments but not a token.
            continue;
        }

        Impl::Token token;
        token.text = text;

        if (!impl_->afterTerminator && text == "--") {
            impl_->afterTerminator = true;
            continue;
        }
        if (!impl_->afterTerminator && looksLikeOption(text)) {
            token.isOption = true;
            const std::size_t equals = text.find('=');
            if (equals == std::string::npos) {
                token.name = text;
            } else {
                token.name = text.substr(0, equals);
                token.inlineValue = text.substr(equals + 1);
                token.hasInlineValue = true;
            }
        }
        impl_->tokens.push_back(std::move(token));
    }

    impl_->resolve();
}

bool CommandLine::helpRequested() const { return has("-h") || has("--help"); }

bool CommandLine::versionRequested() const { return has("-v") || has("--version"); }

void CommandLine::finalize() {
    impl_->resolve();

    if (!impl_->unknown.empty()) {
        fail("未知选项：" + impl_->unknown.front());
        return;
    }

    for (const CommandLineOption& option : impl_->options) {
        if (option.valueName.empty()) {
            continue;
        }
        for (const Impl::Token& token : impl_->tokens) {
            if (token.isOption && token.name == option.name && !token.hasValue) {
                fail("选项 " + option.name + " 缺少值 <" + option.valueName + ">");
                return;
            }
        }
    }
}

std::span<const std::string> CommandLine::unknownOptions() const { return impl_->unknown; }

bool CommandLine::hasError() const { return !impl_->error.empty(); }

const std::string& CommandLine::errorMessage() const { return impl_->error; }

std::string CommandLine::helpText() const {
    std::string program = std::string(programName());
    if (const std::size_t separator = program.find_last_of("\\/"); separator != std::string::npos) {
        program = program.substr(separator + 1);
    }
    if (program.empty()) {
        program = "app";
    }

    std::string text = "用法：" + program + " [选项]";
    if (!impl_->usage.empty()) {
        text += " " + impl_->usage;
    }
    text += "\n\n选项：\n";

    for (const CommandLineOption& option : impl_->options) {
        text += kIndent;
        text += formatOption(option);
        text += '\n';
        if (!option.help.empty()) {
            text += std::string(kIndent) + std::string(kIndent) + option.help + '\n';
        }
    }

    if (!impl_->usage.empty()) {
        text += "\n位置参数：\n";
        text += kIndent;
        text += impl_->usage;
        text += '\n';
    }
    return text;
}

} // namespace jewel
