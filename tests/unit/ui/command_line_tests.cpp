#include <catch_amalgamated.hpp>

#include <jewel/ui/command_line.hpp>

#include <string>
#include <vector>

namespace {

using jewel::CommandLine;

std::vector<std::string> arguments(std::initializer_list<std::string> values) {
    std::vector<std::string> result{"app.exe"};
    result.insert(result.end(), values.begin(), values.end());
    return result;
}

} // namespace

TEST_CASE("Options and positionals are separated", "[commandline]") {
    CommandLine cli;
    cli.addOption({.name = "--file", .valueName = "path", .help = "open"});
    cli.parse(arguments({"alpha", "--file", "notes.txt", "beta"}));

    CHECK(cli.programName() == "app.exe");
    CHECK(cli.args().size() == 5);
    CHECK(cli.positionals().size() == 2);
    CHECK(cli.positionals()[0] == "alpha");
    CHECK(cli.positionals()[1] == "beta");
    REQUIRE(cli.value("--file").has_value());
    CHECK(*cli.value("--file") == "notes.txt");
    CHECK_FALSE(cli.has("--missing"));
}

TEST_CASE("Inline values and repeated options", "[commandline]") {
    CommandLine cli;
    cli.addOption({.name = "--tag", .valueName = "name"});
    cli.parse(arguments({"--tag=one", "--tag", "two"}));

    CHECK(cli.values("--tag").size() == 2);
    CHECK(cli.values("--tag")[0] == "one");
    CHECK(cli.values("--tag")[1] == "two");
    CHECK(*cli.value("--tag") == "one");
    CHECK(cli.positionals().empty());
}

TEST_CASE("Flags do not swallow the following argument", "[commandline]") {
    CommandLine cli;
    cli.addOption({.name = "--safe"});
    cli.parse(arguments({"--safe", "input.txt"}));

    CHECK(cli.has("--safe"));
    CHECK_FALSE(cli.value("--safe").has_value());
    REQUIRE(cli.positionals().size() == 1);
    CHECK(cli.positionals()[0] == "input.txt");
}

TEST_CASE("Double dash ends option parsing", "[commandline]") {
    CommandLine cli;
    cli.parse(arguments({"--", "--not-an-option", "-x"}));

    CHECK(cli.positionals().size() == 2);
    CHECK(cli.positionals()[0] == "--not-an-option");
    CHECK(cli.positionals()[1] == "-x");
    CHECK(cli.unknownOptions().empty());
}

TEST_CASE("Negative numbers stay positional", "[commandline]") {
    CommandLine cli;
    cli.parse(arguments({"-42", "+7"}));

    REQUIRE(cli.positionals().size() == 2);
    CHECK(cli.positionals()[0] == "-42");
    CHECK(cli.positionals()[1] == "+7");
    CHECK(cli.unknownOptions().empty());
}

TEST_CASE("finalize reports unknown options and missing values", "[commandline]") {
    CommandLine unknown;
    unknown.parse(arguments({"--bogus"}));
    REQUIRE(unknown.unknownOptions().size() == 1);
    CHECK(unknown.unknownOptions()[0] == "--bogus");
    unknown.finalize();
    REQUIRE(unknown.hasError());
    CHECK(unknown.errorMessage().find("--bogus") != std::string::npos);

    CommandLine missing;
    missing.parse(arguments({"--design"}));
    missing.finalize();
    REQUIRE(missing.hasError());
    CHECK(missing.errorMessage().find("--design") != std::string::npos);
}

TEST_CASE("Built-in options are always understood", "[commandline]") {
    CommandLine cli;
    cli.parse(arguments({"-h"}));
    CHECK(cli.helpRequested());
    cli.finalize();
    CHECK_FALSE(cli.hasError());

    CommandLine version;
    version.parse(arguments({"--version"}));
    CHECK(version.versionRequested());
    version.finalize();
    CHECK_FALSE(version.hasError());

    CommandLine design;
    design.parse(arguments({"--design", "fluent2"}));
    CHECK(*design.value("--design") == "fluent2");
    design.finalize();
    CHECK_FALSE(design.hasError());
}

TEST_CASE("Help text lists usage and every option", "[commandline]") {
    CommandLine cli;
    cli.setUsage("[文件]");
    cli.addOption({.name = "--title", .valueName = "text", .help = "window title"});
    cli.parse(arguments({}));

    const std::string help = cli.helpText();
    CHECK(help.find("app.exe") != std::string::npos);
    CHECK(help.find("[文件]") != std::string::npos);
    CHECK(help.find("--log-level <level>") != std::string::npos);
    CHECK(help.find("--title <text>") != std::string::npos);
    CHECK(help.find("window title") != std::string::npos);
}

TEST_CASE("fail keeps the first error", "[commandline]") {
    CommandLine cli;
    cli.fail("first");
    cli.fail("second");
    CHECK(cli.hasError());
    CHECK(cli.errorMessage() == "first");
}
