#include <catch_amalgamated.hpp>

#include <jewel/core/result.hpp>

#include <string>

TEST_CASE("Result carries a value", "[result]") {
    jewel::Result<int> result = 7;

    CHECK(result.hasValue());
    CHECK(static_cast<bool>(result));
    CHECK(result.value() == 7);
    CHECK(*result == 7);
    CHECK(result.valueOr(0) == 7);
}

TEST_CASE("Result carries an error", "[result]") {
    jewel::Result<int> result = jewel::Error{jewel::ErrorCode::NotFound, "missing"};

    CHECK_FALSE(result.hasValue());
    CHECK_FALSE(static_cast<bool>(result));
    CHECK(result.error().code == jewel::ErrorCode::NotFound);
    CHECK(result.error().message == "missing");
    CHECK(result.valueOr(9) == 9);
}

TEST_CASE("Misusing a Result throws LogicError", "[result]") {
    jewel::Result<int> failure = jewel::Error{jewel::ErrorCode::ParseError, "bad input"};
    CHECK_THROWS_AS(failure.value(), jewel::LogicError);

    jewel::Result<int> success = 1;
    CHECK_THROWS_AS(success.error(), jewel::LogicError);
}

TEST_CASE("Result<void> models success and failure", "[result]") {
    const jewel::Result<void> ok;
    CHECK(ok.hasValue());
    CHECK_NOTHROW(ok.value());

    const jewel::Result<void> failed = jewel::Error{jewel::ErrorCode::Cancelled, "aborted"};
    CHECK_FALSE(failed.hasValue());
    CHECK(failed.error().code == jewel::ErrorCode::Cancelled);
    CHECK_THROWS_AS(failed.value(), jewel::LogicError);
}

TEST_CASE("Errors expose their message through what()", "[result]") {
    const jewel::Error error{jewel::ErrorCode::IoError, "disk on fire"};

    CHECK(std::string(error.what()) == "disk on fire");
}

TEST_CASE("Error codes have stable names", "[result]") {
    CHECK(jewel::toString(jewel::ErrorCode::InvalidArgument) == "InvalidArgument");
    CHECK(jewel::toString(jewel::ErrorCode::DeviceLost) == "DeviceLost");
}
