#include "definitions-reader/definition-id-checker.h"
#include "locale/language-switcher.h"
#include "view/display-messages.h"
#include <cstdint>
#include <doctest/doctest.h>
#include <fmt/format.h>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

TEST_CASE("DefinitionIdChecker sequential IDs and commit")
{
    DefinitionIdChecker checker(DefinitionIdOrder::SEQUENTIAL, { 1, 3 }, "artifact");
    CHECK_THROWS_AS(checker.commit(), std::logic_error);
    CHECK_EQ(checker.check(2).error().code, ParseErrorType::NON_SEQUENTIAL_RECORDS);
    CHECK_EQ(checker.check(2).error().reason, fmt::format(_("{}の最初の ID は {} です", "The first {} ID must be {}"), "artifact", 1));
    for (int id = 1; id <= 3; ++id) {
        REQUIRE_UNARY(checker.read(id));
        CHECK_EQ(checker.last_id(), (id == 1 ? tl::nullopt : tl::optional<int>(id - 1)));
        REQUIRE_UNARY(checker.check(id));
        checker.commit();
        CHECK_EQ(checker.last_id(), id);
        CHECK_EQ(checker.check(id).error().code, ParseErrorType::NON_SEQUENTIAL_RECORDS);
    }
    DefinitionIdChecker seeded(DefinitionIdOrder::SEQUENTIAL, { 1, 4 }, "artifact", 2);
    CHECK_EQ(seeded.check(4).error().reason, fmt::format(_("{}の ID '{}' は直前の ID '{}' の次（{}）ではありません", "{} ID '{}' does not follow previous ID '{}' (expected {})"), "artifact", 4, 2, 3));
    REQUIRE_UNARY(seeded.check(3));
    seeded.commit();
    CHECK_EQ(seeded.last_id(), 3);
}

TEST_CASE("DefinitionIdChecker increasing and unordered IDs")
{
    DefinitionIdChecker increasing(DefinitionIdOrder::STRICTLY_INCREASING, { 0, 10 }, "race");
    REQUIRE_UNARY(increasing.check(2));
    increasing.commit();
    CHECK_EQ(increasing.check(2).error().code, ParseErrorType::NON_SEQUENTIAL_RECORDS);
    CHECK_EQ(increasing.check(1).error().reason, fmt::format(_("{}の ID '{}' は直前の ID '{}' より大きくありません", "{} ID '{}' is not greater than previous ID '{}'"), "race", 1, 2));
    REQUIRE_UNARY(increasing.check(10));
    increasing.commit();
    DefinitionIdChecker unique(DefinitionIdOrder::UNIQUE, { 0, 10 }, "terrain");
    REQUIRE_UNARY(unique.check(10));
    REQUIRE_UNARY(unique.check(10));
    CHECK_UNARY_FALSE(unique.last_id());
    unique.commit();
    REQUIRE_UNARY(unique.check(0));
    unique.commit();
    CHECK_EQ(unique.check(10).error().reason, fmt::format(_("{}の ID '{}' は重複しています", "{} ID '{}' is duplicated"), "terrain", 10));
}

TEST_CASE("DefinitionIdChecker remembers committed IDs in every order")
{
    for (const auto order : { DefinitionIdOrder::SEQUENTIAL, DefinitionIdOrder::STRICTLY_INCREASING, DefinitionIdOrder::UNIQUE }) {
        CAPTURE(static_cast<int>(order));
        DefinitionIdChecker checker(order, { 0, 3 }, "class");
        // 確定する前の ID は、定義されたものとして扱わない
        REQUIRE_UNARY(checker.check(0));
        CHECK_UNARY_FALSE(checker.is_defined(0));
        checker.commit();
        CHECK_UNARY(checker.is_defined(0));
        REQUIRE_UNARY(checker.check(1));
        checker.commit();
        CHECK_UNARY(checker.is_defined(1));
        CHECK_UNARY_FALSE(checker.is_defined(2));
        CHECK_UNARY_FALSE(checker.is_defined(3));
    }
}

TEST_CASE("DefinitionIdChecker rejects invalid IDs and clears pending")
{
    DefinitionIdChecker checker(DefinitionIdOrder::STRICTLY_INCREASING, { 0, 32766 }, "item");
    CHECK_EQ(checker.read(nullptr).error().code, ParseErrorType::TOO_FEW_ARGUMENTS);
    CHECK_EQ(checker.read(nullptr).error().reason, fmt::format(_("{}の ID がありません", "Missing {} ID"), "item"));
    std::vector<nlohmann::json> invalid;
    invalid.emplace_back(1.5);
    invalid.emplace_back("1");
    invalid.emplace_back(true);
    for (const auto &value : invalid) {
        CHECK_EQ(checker.read(value).error().code, ParseErrorType::INVALID_TYPE);
        CHECK_EQ(checker.read(value).error().reason, fmt::format(_("{}の ID は整数ではありません", "{} ID is not an integer"), "item"));
    }
    CHECK_EQ(checker.read(std::numeric_limits<std::uint64_t>::max()).error().code, ParseErrorType::INVALID_VALUE);
    CHECK_EQ(checker.read(70000).error().reason, fmt::format(_("{}の ID '{}' は {}～{} の範囲外です", "{} ID '{}' is outside the range {} to {}"), "item", "70000", 0, 32766));
    CHECK_EQ(checker.check(-1).error().code, ParseErrorType::INVALID_VALUE);
    CHECK_EQ(checker.check(32767).error().code, ParseErrorType::INVALID_VALUE);
    REQUIRE_UNARY(checker.check(0));
    CHECK_UNARY_FALSE(checker.check(-1));
    CHECK_THROWS_AS(checker.commit(), std::logic_error);
    REQUIRE_UNARY(checker.read(0));
    CHECK_UNARY_FALSE(checker.read(nullptr));
    CHECK_THROWS_AS(checker.commit(), std::logic_error);
    REQUIRE_UNARY(checker.check(0));
    checker.commit();
    REQUIRE_UNARY(checker.read(32766));
    checker.commit();
    CHECK_EQ(checker.last_id(), 32766);
}

TEST_CASE("DefinitionIdChecker read_and_report preserves IDs and diagnostics")
{
    DefinitionIdChecker checker(DefinitionIdOrder::SEQUENTIAL, { 1, 3 }, "item");
    ScopedMessageCapture capture;
    REQUIRE_EQ(checker.read_and_report(1), 1);
    CHECK_UNARY(capture.messages().empty());
    CHECK_UNARY_FALSE(checker.last_id());
    checker.commit();
    CHECK_EQ(checker.last_id(), 1);

    const std::vector<nlohmann::json> invalid{
        nullptr,
        "1",
        1.5,
        true,
        nlohmann::json::array(),
        nlohmann::json::object(),
        -1,
        4,
        std::numeric_limits<std::uint64_t>::max(),
        1,
        3,
    };
    for (const auto &value : invalid) {
        CAPTURE(value);
        DefinitionIdChecker reference(DefinitionIdOrder::SEQUENTIAL, { 1, 3 }, "item", 1);
        const auto expected = reference.read(value);
        REQUIRE_UNARY_FALSE(expected);
        const auto count = capture.messages().size();
        const auto result = checker.read_and_report(value);
        REQUIRE_UNARY_FALSE(result);
        CHECK_EQ(result.error(), expected.error().code);
        REQUIRE_EQ(capture.messages().size(), count + 1);
        CHECK_EQ(capture.messages().back(), expected.error().reason);
        CHECK_EQ(checker.last_id(), 1);
        CHECK_THROWS_AS(checker.commit(), std::logic_error);
    }
    REQUIRE_EQ(checker.read_and_report(2), 2);
    checker.commit();
    CHECK_EQ(checker.last_id(), 2);
}

TEST_CASE("DefinitionIdChecker read_and_report prints each ordering failure")
{
    for (const auto ordering : { DefinitionIdOrder::SEQUENTIAL, DefinitionIdOrder::STRICTLY_INCREASING, DefinitionIdOrder::UNIQUE }) {
        DefinitionIdChecker checker(ordering, { 1, 3 }, "item");
        DefinitionIdChecker reference(ordering, { 1, 3 }, "item");
        ScopedMessageCapture capture;
        if (ordering == DefinitionIdOrder::SEQUENTIAL) {
            const auto expected = reference.read(2);
            REQUIRE_UNARY_FALSE(expected);
            CHECK_EQ(checker.read_and_report(2).error(), expected.error().code);
            REQUIRE_EQ(capture.messages().size(), 1);
            CHECK_EQ(capture.messages().back(), expected.error().reason);
        }
        REQUIRE_UNARY(checker.read_and_report(1));
        checker.commit();
        REQUIRE_UNARY(reference.read(1));
        reference.commit();
        const auto expected = reference.read(1);
        const auto count = capture.messages().size();
        CHECK_EQ(checker.read_and_report(1).error(), expected.error().code);
        REQUIRE_EQ(capture.messages().size(), count + 1);
        CHECK_EQ(capture.messages().back(), expected.error().reason);
    }
}

TEST_CASE("DefinitionIdChecker direct and JSON range diagnostics agree")
{
    DefinitionIdChecker checker(DefinitionIdOrder::UNIQUE, { -2, 2 }, "item");
    for (const auto id : { std::numeric_limits<int>::min(), -3, 3, std::numeric_limits<int>::max() }) {
        const auto direct = checker.check(id);
        const auto parsed = checker.read(id);
        REQUIRE_UNARY_FALSE(direct);
        REQUIRE_UNARY_FALSE(parsed);
        CHECK_EQ(direct.error().code, parsed.error().code);
        CHECK_EQ(direct.error().reason, parsed.error().reason);
    }
    for (const auto id : { -2, 2 }) {
        REQUIRE_EQ(checker.check(id), id);
        REQUIRE_EQ(checker.read(id), id);
    }
    for (const auto &value : { nlohmann::json(std::numeric_limits<std::int64_t>::min()), nlohmann::json(std::numeric_limits<std::uint64_t>::max()) }) {
        const auto result = checker.read(value);
        REQUIRE_UNARY_FALSE(result);
        CHECK_EQ(result.error().code, ParseErrorType::INVALID_VALUE);
        CHECK_EQ(result.error().reason, fmt::format(_("{}の ID '{}' は {}～{} の範囲外です", "{} ID '{}' is outside the range {} to {}"), "item", value.dump(), -2, 2));
    }
}

/*!
 * @brief check_and_report() は check() と同じ結果を返し、失敗した時だけ理由をそのまま1件表示する
 */
TEST_CASE("DefinitionIdChecker check_and_report prints the check failure reason")
{
    for (const auto ordering : { DefinitionIdOrder::SEQUENTIAL, DefinitionIdOrder::STRICTLY_INCREASING, DefinitionIdOrder::UNIQUE }) {
        DefinitionIdChecker checker(ordering, { 1, 3 }, "item");
        DefinitionIdChecker reference(ordering, { 1, 3 }, "item");
        ScopedMessageCapture capture;
        REQUIRE_EQ(checker.check_and_report(1), 1);
        CHECK_UNARY(capture.messages().empty());
        CHECK_UNARY_FALSE(checker.last_id());
        checker.commit();
        CHECK_EQ(checker.last_id(), 1);
        REQUIRE_UNARY(reference.check(1));
        reference.commit();

        for (const auto id : { std::numeric_limits<int>::min(), 0, 1, 4, std::numeric_limits<int>::max() }) {
            CAPTURE(id);
            const auto expected = reference.check(id);
            REQUIRE_UNARY_FALSE(expected);
            const auto count = capture.messages().size();
            const auto result = checker.check_and_report(id);
            REQUIRE_UNARY_FALSE(result);
            CHECK_EQ(result.error(), expected.error().code);
            REQUIRE_EQ(capture.messages().size(), count + 1);
            CHECK_EQ(capture.messages().back(), expected.error().reason);
            CHECK_EQ(checker.last_id(), 1);
            CHECK_THROWS_AS(checker.commit(), std::logic_error);
        }
    }
}

/*!
 * @brief report_id_check_result() は成功をそのまま返し、失敗した時だけ理由を1件表示してエラーコードを返す
 */
TEST_CASE("report_id_check_result passes IDs through and prints each failure reason once")
{
    ScopedMessageCapture capture;
    const auto passed = report_id_check_result(tl::expected<int, IdCheckFailure>(7));
    REQUIRE_UNARY(passed);
    CHECK_EQ(*passed, 7);
    CHECK_UNARY(capture.messages().empty());

    for (const auto code : { ParseErrorType::TOO_FEW_ARGUMENTS, ParseErrorType::INVALID_TYPE, ParseErrorType::INVALID_VALUE, ParseErrorType::NON_SEQUENTIAL_RECORDS }) {
        CAPTURE(static_cast<int>(code));
        const auto count = capture.messages().size();
        const auto reason = fmt::format("reason {}", static_cast<int>(code));
        const auto result = report_id_check_result(tl::make_unexpected(IdCheckFailure{ code, reason }));
        REQUIRE_UNARY_FALSE(result);
        CHECK_EQ(result.error(), code);
        REQUIRE_EQ(capture.messages().size(), count + 1);
        CHECK_EQ(capture.messages().back(), reason);
    }
}
