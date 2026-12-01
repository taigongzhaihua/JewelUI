#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <jewel/core/export.hpp>

namespace jewel {

/// Help entry an application contributes from onConfigure(). A non-empty
/// valueName announces that the option takes a value.
struct CommandLineOption {
    std::string name;       // "--output"
    std::string valueName;  // "path"; empty for a flag
    std::string help;
};

/// Parsed command line. Built by Application before onConfigure(), then handed to
/// the application which may register its own options and read values.
class JEWEL_API CommandLine {
public:
    CommandLine();
    ~CommandLine();

    CommandLine(const CommandLine&) = delete;
    CommandLine& operator=(const CommandLine&) = delete;

    std::string_view programName() const;
    /// Raw arguments including the program name.
    std::span<const std::string> args() const;
    /// Arguments that are neither options nor option values.
    std::span<const std::string> positionals() const;

    bool has(std::string_view option) const;
    std::optional<std::string_view> value(std::string_view option) const;
    /// Every value given for a repeatable option, in order.
    std::span<const std::string> values(std::string_view option) const;

    /// Registers an option so it appears in --help and stops being "unknown".
    /// Options that take a value also claim the following argument.
    void addOption(CommandLineOption option);
    /// Extra usage line printed after the program name.
    void setUsage(std::string_view usage);
    /// Reports a usage error; run() prints it with the usage text and exits
    /// non-zero.
    void fail(std::string message);

    // --- framework use -------------------------------------------------------

    /// Names of options that were parsed but never registered.
    std::span<const std::string> unknownOptions() const;
    bool hasError() const;
    const std::string& errorMessage() const;
    /// Formatted help: usage, built-in options and application options.
    std::string helpText() const;

    /// Splits `arguments` (program name first) into options and positionals.
    void parse(std::vector<std::string> arguments);
    bool helpRequested() const;
    bool versionRequested() const;
    /// Resolves values against the registered options and records the first usage
    /// error (unknown option, missing value).
    void finalize();

private:
    friend class Application;
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jewel
