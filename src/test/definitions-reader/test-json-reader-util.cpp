/*!
 * @file test-json-reader-util.cpp
 * @brief 定義ファイル(JSON)読込の共通ユーティリティのテスト
 *
 * 各リーダーがJSONから値を取り出すのに使う get_json_value / info_set_* を検証する。
 * ここが誤ると全ての定義ファイルの読込に影響するため、正常系だけでなく
 * キー欠落・型不一致・範囲外のときに返すエラーコードと、
 * そのときに格納先の変数を書き換えないことも確かめる。
 */

#include "definitions-reader/json-reader-util.h"

#include "definitions-reader/parse-error-types.h"
#include "definitions-reader/symbol-reader-util.h"
#include "term/gameterm.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "util/dice.h"

#ifdef JP
#endif

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>
#include <tl/expected.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

TEST_CASE("JSON definition roots require an object containing the named array")
{
    const std::vector<nlohmann::json> invalid_roots = {
        nullptr,
        true,
        1,
        "vaults",
        nlohmann::json::array(),
        nlohmann::json::object(),
        { { "other", nlohmann::json::array() } },
        { { "vaults", nullptr } },
        { { "vaults", 1 } },
        { { "vaults", "bad" } },
        { { "vaults", nlohmann::json::object() } },
    };
    for (const auto &root : invalid_roots) {
        const auto saved = root;
        CHECK_NE(test::to_error_code(info_validate_json_array(root, "vaults")), ParseErrorType::NONE);
        CHECK_EQ(root, saved);
    }
}

TEST_CASE("Empty definition arrays are rejected only when requested")
{
    const nlohmann::json empty = { { "vaults", nlohmann::json::array() } };
    CHECK_UNARY(info_validate_json_array(empty, "vaults").has_value());
    CHECK_EQ(test::to_error_code(info_validate_json_array(empty, "vaults", false)), ParseErrorType::INVALID_VALUE);
    const nlohmann::json nonempty = { { "vaults", { { { "id", 0 } } } } };
    CHECK_UNARY(info_validate_json_array(nonempty, "vaults", false).has_value());
    CHECK_EQ(test::to_error_code(info_validate_json_array(nonempty, "missing", false)), ParseErrorType::TOO_FEW_ARGUMENTS);
}

namespace {

//! info_set_integer がenum型を扱えることを確かめるためのenum
enum class TestKind : int {
    NONE = 0,
    FIRST = 1,
    LAST = 10,
};

enum class TestNarrowKind : std::uint8_t {
    FIRST = 1,
};

//! 実行中のビルドで info_set_string が読むキーと、読まない方のキー
#ifdef JP
constexpr auto LANG_KEY = "ja";
constexpr auto OTHER_LANG_KEY = "en";
#else
constexpr auto LANG_KEY = "en";
constexpr auto OTHER_LANG_KEY = "ja";
#endif

//! 値が格納されなかったことを確認するための、テスト内では現れない番兵値
constexpr auto SENTINEL = -12345;

#ifdef JP
//! 文字コード変換のテストに使うUTF-8のバイト列 ("テスト")。
//! ソースの文字コード変換の影響を受けないよう、エスケープでバイト列を直接書く。
//! const char* にすると失敗時にポインタ値が表示されるため std::string で持つ
const std::string UTF8_TEST_STRING = "\xe3\x83\x86\xe3\x82\xb9\xe3\x83\x88";
#endif

}

TEST_CASE("get_json_value returns the value of the key")
{
    const auto json = nlohmann::json::parse(R"({ "level": 5, "nested": { "inner": 1 } })");

    SUBCASE("existing key")
    {
        const auto &value = get_json_value(json, "level");
        REQUIRE_UNARY(value.is_number_integer());
        CHECK_EQ(value.get<int>(), 5);
    }

    SUBCASE("nested object is returned as it is")
    {
        const auto &nested = get_json_value(json, "nested");
        REQUIRE_UNARY(nested.is_object());
        const auto &inner = get_json_value(nested, "inner");
        CHECK_EQ(inner.get<int>(), 1);
    }

    SUBCASE("missing key")
    {
        const auto &value = get_json_value(json, "unknown");
        CHECK_UNARY(value.is_null());
    }
}

TEST_CASE("get_json_value returns null for a key whose value is null")
{
    // 定義ファイルにnullと書かれたキーは、書かれていないキーと同じ扱いになる。
    // info_set_* はいずれもこの性質に依存している
    const auto json = nlohmann::json::parse(R"({ "key": null })");

    const auto &value = get_json_value(json, "key");
    CHECK_UNARY(value.is_null());
}

TEST_CASE("get_json_value returns null for a non-object JSON")
{
    // 定義ファイル側の記述が誤っていても、キー取得は例外ではなくnullになる
    for (const auto *const json_str : { "[ 1, 2, 3 ]", R"("string")", "42", "1.5", "true", "null" }) {
        CAPTURE(json_str);

        const auto json = nlohmann::json::parse(json_str);
        const auto &value = get_json_value(json, "key");
        CHECK_UNARY(value.is_null());
    }
}

TEST_CASE("info_set_integer stores the value")
{
    auto data = SENTINEL;

    SUBCASE("positive value")
    {
        CHECK_UNARY(info_set_integer(nlohmann::json(100), data, true).has_value());
        CHECK_EQ(data, 100);
    }

    SUBCASE("negative value")
    {
        CHECK_UNARY(info_set_integer(nlohmann::json(-100), data, true).has_value());
        CHECK_EQ(data, -100);
    }

    SUBCASE("optional key is stored as well")
    {
        // 必須でないキーでも、値が書かれていれば格納する
        CHECK_UNARY(info_set_integer(nlohmann::json(100), data, false).has_value());
        CHECK_EQ(data, 100);
    }

    SUBCASE("value stored into a short")
    {
        short short_data = 0;
        CHECK_UNARY(info_set_integer(nlohmann::json(30000), short_data, true).has_value());
        CHECK_EQ(short_data, 30000);
    }

    SUBCASE("enum value")
    {
        auto kind = TestKind::NONE;
        CHECK_UNARY(info_set_integer(nlohmann::json(1), kind, true).has_value());
        CHECK_EQ(kind, TestKind::FIRST);
    }

    SUBCASE("enum underlying type is checked before conversion")
    {
        auto kind = TestNarrowKind::FIRST;
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(257), kind, true)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(kind, TestNarrowKind::FIRST);
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(-1), kind, true)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(kind, TestNarrowKind::FIRST);
    }

    SUBCASE("no range still checks the destination type")
    {
        std::uint8_t narrow_data = 123;
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(300), narrow_data, true)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(narrow_data, 123);
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(-1), narrow_data, false)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(narrow_data, 123);
        CHECK_UNARY(info_set_integer(nlohmann::json(255), narrow_data, true).has_value());
        CHECK_EQ(narrow_data, 255);
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(256), narrow_data, true, Range(0, 9999))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(narrow_data, 255);
    }
}

TEST_CASE("info_set_integer treats a null JSON as an unwritten key")
{
    auto data = SENTINEL;
    const nlohmann::json null_json;

    SUBCASE("required key is an error")
    {
        CHECK_EQ(test::to_error_code(info_set_integer(null_json, data, true)), ParseErrorType::TOO_FEW_ARGUMENTS);
    }

    SUBCASE("optional key is not an error")
    {
        CHECK_UNARY(info_set_integer(null_json, data, false).has_value());
    }

    // どちらの場合も格納先は元の値のままにしておく必要がある
    CHECK_EQ(data, SENTINEL);
}

TEST_CASE("info_set_integer rejects a non-integer JSON")
{
    auto data = SENTINEL;

    SUBCASE("string")
    {
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json("100"), data, true)), ParseErrorType::INVALID_TYPE);
    }

    SUBCASE("floating point number")
    {
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(1.5), data, true)), ParseErrorType::INVALID_TYPE);
    }

    SUBCASE("boolean")
    {
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(true), data, true)), ParseErrorType::INVALID_TYPE);
    }

    SUBCASE("optional key is an error too")
    {
        // 必須でなくても、書かれている値の型が誤っていれば見逃さない
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json("100"), data, false)), ParseErrorType::INVALID_TYPE);
    }

    SUBCASE("containers are not integers")
    {
        for (const auto &json : { nlohmann::json::array(), nlohmann::json::object() }) {
            for (const auto is_required : { false, true }) {
                CHECK_EQ(test::to_error_code(info_set_integer(json, data, is_required)), ParseErrorType::INVALID_TYPE);
                CHECK_EQ(data, SENTINEL);
            }
        }
    }

    CHECK_EQ(data, SENTINEL);
}

TEST_CASE("info_set_integer checks the value range")
{
    auto data = SENTINEL;

    SUBCASE("both ends of the range are valid")
    {
        CHECK_UNARY(info_set_integer(nlohmann::json(0), data, true, Range(0, 128)).has_value());
        CHECK_EQ(data, 0);

        CHECK_UNARY(info_set_integer(nlohmann::json(128), data, true, Range(0, 128)).has_value());
        CHECK_EQ(data, 128);
    }

    SUBCASE("below the range")
    {
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(-1), data, true, Range(0, 128))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, SENTINEL);
    }

    SUBCASE("above the range")
    {
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(129), data, true, Range(0, 128))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, SENTINEL);
    }

    SUBCASE("range containing negative numbers")
    {
        CHECK_UNARY(info_set_integer(nlohmann::json(-99), data, true, Range(-99, 99)).has_value());
        CHECK_EQ(data, -99);

        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(-100), data, true, Range(-99, 99))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, -99);
    }

    SUBCASE("enum value out of the range")
    {
        auto kind = TestKind::NONE;
        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(11), kind, true, Range(0, 10))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(kind, TestKind::NONE);

        CHECK_UNARY(info_set_integer(nlohmann::json(10), kind, true, Range(0, 10)).has_value());
        CHECK_EQ(kind, TestKind::LAST);
    }

    SUBCASE("value which does not fit in the destination type")
    {
        // 範囲外の値が格納先の型で表現できない場合も範囲チェックで弾く。
        // 格納先の型へ変換してから範囲を見ると、uint8_t への 300 は 44 に切り詰められて
        // Range(0, 255) を通ってしまう (terrain の "power" がこの形で読まれている)。
        // 番兵値は切り詰め後の値 (44, 255) と重ならないものにする
        constexpr uint8_t uint8_sentinel = 123;
        auto uint8_data = uint8_sentinel;

        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(300), uint8_data, true, Range(0, 255))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(uint8_data, uint8_sentinel);

        CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(-1), uint8_data, true, Range(0, 255))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(uint8_data, uint8_sentinel);

        CHECK_UNARY(info_set_integer(nlohmann::json(255), uint8_data, true, Range(0, 255)).has_value());
        CHECK_EQ(uint8_data, 255);
    }
}

TEST_CASE("info_set_integer checks signed int boundaries before conversion")
{
    constexpr auto minimum = std::numeric_limits<int>::min();
    constexpr auto maximum = std::numeric_limits<int>::max();
    auto data = SENTINEL;

    CHECK_UNARY(info_set_integer(nlohmann::json(minimum), data, true, Range(minimum, maximum)).has_value());
    CHECK_EQ(data, minimum);
    CHECK_UNARY(info_set_integer(nlohmann::json(maximum), data, true, Range(minimum, maximum)).has_value());
    CHECK_EQ(data, maximum);

    const auto below = static_cast<std::int64_t>(minimum) - 1;
    const auto above = static_cast<std::int64_t>(maximum) + 1;
    CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(below), data, true, Range(minimum, maximum))), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(data, maximum);
    CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(above), data, true, Range(minimum, maximum))), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(data, maximum);
}

TEST_CASE("info_set_integer checks unsigned JSON values and numeric types")
{
    auto data = SENTINEL;
    constexpr auto maximum = std::numeric_limits<int>::max();
    const auto unsigned_maximum = nlohmann::json(static_cast<std::uint64_t>(maximum));
    const auto unsigned_above = nlohmann::json(static_cast<std::uint64_t>(maximum) + 1);

    CHECK_UNARY(info_set_integer(unsigned_maximum, data, true, Range(0, maximum)).has_value());
    CHECK_EQ(data, maximum);
    CHECK_EQ(test::to_error_code(info_set_integer(unsigned_above, data, true, Range(0, maximum))), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(data, maximum);
    CHECK_EQ(test::to_error_code(info_set_integer(nlohmann::json(1.0), data, true, Range(0, maximum))), ParseErrorType::INVALID_TYPE);
    CHECK_EQ(data, maximum);
}

TEST_CASE("info_set_integer checks large unsigned JSON range and storage")
{
    const auto largest = std::numeric_limits<std::uint64_t>::max();
    const auto json = nlohmann::json::parse("18446744073709551615");
    REQUIRE_UNARY(json.is_number_unsigned());
    auto data = SENTINEL;

    CHECK_EQ(test::to_error_code(info_set_integer(json, data, true, Range(-1, 1))), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(data, SENTINEL);
    CHECK_EQ(test::to_error_code(info_set_integer(json, data, false, Range(std::numeric_limits<int>::min(), std::numeric_limits<int>::max()))), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(data, SENTINEL);

    std::uint64_t unsigned_data = 0;
    CHECK_UNARY(info_set_integer(json, unsigned_data, true).has_value());
    CHECK_EQ(unsigned_data, largest);
}

TEST_CASE("info_set_integer compares unsigned JSON values with signed range bounds")
{
    for (const auto is_required : { false, true }) {
        const nlohmann::json zero = std::uint64_t(0);
        REQUIRE_UNARY(zero.is_number_unsigned());
        auto data = SENTINEL;

        CHECK_UNARY(info_set_integer(zero, data, is_required, Range(-1, 1)).has_value());
        CHECK_EQ(data, 0);
        CHECK_EQ(test::to_error_code(info_set_integer(zero, data, is_required, Range(-3, -1))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, 0);
        CHECK_EQ(test::to_error_code(info_set_integer(zero, data, is_required, Range(1, 3))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, 0);
    }
}

TEST_CASE("info_set_string picks the string of the language of the build")
{
    nlohmann::json json;
    json[LANG_KEY] = "name-of-this-build";
    json[OTHER_LANG_KEY] = "name-of-the-other-build";

    std::string data;
    CHECK_UNARY(info_set_string(json, data, true).has_value());
    CHECK_EQ(data, "name-of-this-build");
}

TEST_CASE("info_set_string ignores malformed values of the other language")
{
    const std::vector<nlohmann::json> ignored_values = {
        nullptr,
        true,
        100,
        nlohmann::json::array(),
        nlohmann::json::object(),
        std::string("\xff"),
        std::string("a\0b", 3),
    };
    for (const auto &ignored : ignored_values) {
        for (const auto is_required : { false, true }) {
            nlohmann::json json = { { LANG_KEY, "selected" }, { OTHER_LANG_KEY, ignored } };
            std::string data = "unchanged";
            CHECK_UNARY(info_set_string(json, data, is_required).has_value());
            CHECK_EQ(data, "selected");

            json.erase(LANG_KEY);
            data = "unchanged";
            CHECK_EQ(test::to_error_code(info_set_string(json, data, is_required)), (is_required ? ParseErrorType::TOO_FEW_ARGUMENTS : ParseErrorType::NONE));
            CHECK_EQ(data, "unchanged");
        }
    }
}

TEST_CASE("info_set_string stores an empty selected string")
{
    for (const auto is_required : { false, true }) {
        const nlohmann::json json = { { LANG_KEY, "" }, { OTHER_LANG_KEY, nullptr } };
        std::string data = "unchanged";
        CHECK_UNARY(info_set_string(json, data, is_required).has_value());
        CHECK_UNARY(data.empty());
    }
}

TEST_CASE("info_set_string preserves the language-specific embedded NUL behavior")
{
    const std::string value("a\0b", 3);
    const nlohmann::json json = { { LANG_KEY, value } };
    for (const auto is_required : { false, true }) {
        std::string data = "unchanged";
#ifdef JP
        CHECK_EQ(test::to_error_code(info_set_string(json, data, is_required)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, "unchanged");
#else
        CHECK_UNARY(info_set_string(json, data, is_required).has_value());
        CHECK_EQ(data, value);
#endif
    }
}

TEST_CASE("info_set_string leaves malformed UTF-8 handling to the existing conversion")
{
    const std::string value("\xff");
    const nlohmann::json json = { { LANG_KEY, value } };
    for (const auto is_required : { false, true }) {
        std::string data = "unchanged";
#ifdef JP
        // 内部の文字コードは UTF-8 なので、UTF-8 として読めない文字列は不正な値として格納しない
        CHECK_EQ(test::to_error_code(info_set_string(json, data, is_required)), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(data, "unchanged");
#else
        CHECK_UNARY(info_set_string(json, data, is_required).has_value());
        CHECK_EQ(data, value);
#endif
    }
}

TEST_CASE("info_set_string rejects all non-string selected values without changing output")
{
    const std::vector<nlohmann::json> invalid_values = {
        nullptr,
        true,
        100,
        1.5,
        nlohmann::json::array(),
        nlohmann::json::object(),
    };
    for (const auto &value : invalid_values) {
        for (const auto is_required : { false, true }) {
            const nlohmann::json json = { { LANG_KEY, value }, { OTHER_LANG_KEY, "other" } };
            std::string data = "unchanged";
            CHECK_EQ(test::to_error_code(info_set_string(json, data, is_required)), ParseErrorType::INVALID_TYPE);
            CHECK_EQ(data, "unchanged");
        }
    }
}

#ifdef JP
TEST_CASE("info_set_string stores the UTF-8 string as is")
{
    nlohmann::json json;
    json["ja"] = UTF8_TEST_STRING;

    std::string data;
    REQUIRE_UNARY(info_set_string(json, data, true).has_value());

    // 内部の文字コードは UTF-8 なので、変換せずに元のバイト列のまま格納する
    CHECK_EQ(data, UTF8_TEST_STRING);
}
#endif

TEST_CASE("info_set_string treats a missing string as an unwritten key")
{
    std::string data = "unchanged";

    SUBCASE("null JSON")
    {
        const nlohmann::json null_json;

        CHECK_EQ(test::to_error_code(info_set_string(null_json, data, true)), ParseErrorType::TOO_FEW_ARGUMENTS);
        CHECK_UNARY(info_set_string(null_json, data, false).has_value());
    }

    SUBCASE("object which has only the key of the other language")
    {
        nlohmann::json json;
        json[OTHER_LANG_KEY] = "name-of-the-other-build";

        CHECK_EQ(test::to_error_code(info_set_string(json, data, true)), ParseErrorType::TOO_FEW_ARGUMENTS);
        CHECK_UNARY(info_set_string(json, data, false).has_value());
    }

    CHECK_EQ(data, "unchanged");
}

TEST_CASE("info_set_string rejects a JSON of an invalid type")
{
    std::string data = "unchanged";

    SUBCASE("string written directly instead of an object")
    {
        // 言語別のオブジェクトではなく文字列が直接書かれている場合
        CHECK_EQ(test::to_error_code(info_set_string(nlohmann::json("name"), data, true)), ParseErrorType::INVALID_TYPE);
        CHECK_EQ(test::to_error_code(info_set_string(nlohmann::json("name"), data, false)), ParseErrorType::INVALID_TYPE);
    }

    SUBCASE("the value of the language key is not a string")
    {
        nlohmann::json json;
        json[LANG_KEY] = 100;

        CHECK_EQ(test::to_error_code(info_set_string(json, data, true)), ParseErrorType::INVALID_TYPE);
        CHECK_EQ(test::to_error_code(info_set_string(json, data, false)), ParseErrorType::INVALID_TYPE);
    }

    CHECK_EQ(data, "unchanged");
}

TEST_CASE("info_set_dice parses the dice string")
{
    Dice dice;

    SUBCASE("single digit")
    {
        CHECK_UNARY(info_set_dice(nlohmann::json("3d5"), dice, true).has_value());
        CHECK_EQ(dice, Dice(3, 5));
    }

    SUBCASE("multiple digits")
    {
        CHECK_UNARY(info_set_dice(nlohmann::json("10d100"), dice, true).has_value());
        CHECK_EQ(dice, Dice(10, 100));
    }

    SUBCASE("optional string is parsed as well")
    {
        CHECK_UNARY(info_set_dice(nlohmann::json("3d5"), dice, false).has_value());
        CHECK_EQ(dice, Dice(3, 5));
    }
}

/*!
 * @brief 範囲を指定すると、ダイスの個数と面数のどちらかが範囲外なら値を変えずに拒否する
 * @details 範囲を指定しない呼び出し（地形・モンスター）は、これまでどおり int の範囲の値を受け付ける。
 */
TEST_CASE("info_set_dice applies the optional range to both the count and the sides")
{
    for (const auto *text : { "0d0", "255d255", "1d255" }) {
        CAPTURE(text);
        Dice dice(1, 1);
        CHECK_UNARY(info_set_dice(nlohmann::json(text), dice, false, Range(0, 255)).has_value());
        CHECK_EQ(dice, Dice::parse(text));
    }
    for (const auto *text : { "256d1", "1d256", "-1d2", "2d-1" }) {
        CAPTURE(text);
        Dice dice(1, 1);
        CHECK_EQ(test::to_error_code(info_set_dice(nlohmann::json(text), dice, false, Range(0, 255))), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(dice, Dice(1, 1));
        CHECK_UNARY(info_set_dice(nlohmann::json(text), dice, false).has_value());
        CHECK_EQ(dice, Dice::parse(text));
    }
}

TEST_CASE("info_set_dice treats a null JSON as an unwritten key")
{
    Dice dice(1, 1);
    const nlohmann::json null_json;

    CHECK_EQ(test::to_error_code(info_set_dice(null_json, dice, true)), ParseErrorType::TOO_FEW_ARGUMENTS);
    CHECK_UNARY(info_set_dice(null_json, dice, false).has_value());

    CHECK_EQ(dice, Dice(1, 1));
}

TEST_CASE("info_set_dice rejects an invalid dice notation")
{
    Dice dice(1, 1);

    SUBCASE("non-string JSON is a type error")
    {
        const std::vector<nlohmann::json> invalid_values = {
            3,
            1.5,
            true,
            nlohmann::json::array(),
            nlohmann::json::object(),
        };
        for (const auto &json : invalid_values) {
            for (const auto is_required : { false, true }) {
                CHECK_EQ(test::to_error_code(info_set_dice(json, dice, is_required)), ParseErrorType::INVALID_TYPE);
                CHECK_EQ(dice, Dice(1, 1));
            }
        }
    }

    SUBCASE("malformed dice string")
    {
        // Dice::parse が投げる例外は捕捉され、必須かどうかによらずエラーになる
        for (const auto *const dice_str : { "3", "3d", "dice", "" }) {
            CAPTURE(dice_str);

            CHECK_EQ(test::to_error_code(info_set_dice(nlohmann::json(dice_str), dice, true)), ParseErrorType::INVALID_VALUE);
            CHECK_EQ(test::to_error_code(info_set_dice(nlohmann::json(dice_str), dice, false)), ParseErrorType::INVALID_VALUE);
        }
    }

    CHECK_EQ(dice, Dice(1, 1));
}

TEST_CASE("info_set_bool stores the value")
{
    for (const auto is_required : { false, true }) {
        auto data = false;

        CHECK_UNARY(info_set_bool(nlohmann::json(true), data, is_required).has_value());
        CHECK_UNARY(data);

        CHECK_UNARY(info_set_bool(nlohmann::json(false), data, is_required).has_value());
        CHECK_UNARY_FALSE(data);
    }
}

TEST_CASE("info_set_bool preserves null semantics and rejects other non-boolean types")
{
    // 格納先を書き換えないことを確かめるため、既定値の false ではなく true から始める。
    // false で始めると、誤って false を書き込む実装でもテストが通ってしまう
    auto data = true;

    SUBCASE("null JSON")
    {
        const nlohmann::json null_json;

        CHECK_EQ(test::to_error_code(info_set_bool(null_json, data, true)), ParseErrorType::TOO_FEW_ARGUMENTS);
        CHECK_UNARY(info_set_bool(null_json, data, false).has_value());
    }

    SUBCASE("JSON of another type")
    {
        // 必須・任意のどちらでも型不一致を報告し、格納先は変更しない。
        const std::vector<nlohmann::json> invalid_values = {
            "true",
            "false",
            1,
            1.5,
            nlohmann::json::array(),
            nlohmann::json::object(),
        };
        for (const auto &json : invalid_values) {
            CAPTURE(json.type_name());

            CHECK_EQ(test::to_error_code(info_set_bool(json, data, true)), ParseErrorType::INVALID_TYPE);
            CHECK_UNARY(data);
            CHECK_EQ(test::to_error_code(info_set_bool(json, data, false)), ParseErrorType::INVALID_TYPE);
            CHECK_UNARY(data);
        }
    }

    CHECK_UNARY(data);
}

TEST_CASE("Flag arrays preserve token order duplicates and stop at the first error")
{
    std::vector<std::string> seen;
    const auto grab = [&seen](const nlohmann::json &flag) {
        const auto token = flag.get<std::string>();
        seen.push_back(token);
        return token != "UNKNOWN";
    };
    const auto read = [&grab](const nlohmann::json &flags) {
        return test::to_error_code(info_read_flag_array(flags, grab));
    };
    CHECK_EQ(read(nlohmann::json::array()), ParseErrorType::NONE);
    CHECK_UNARY(seen.empty());
    CHECK_EQ(read(1), ParseErrorType::INVALID_TYPE);
    CHECK_EQ(read(nullptr), ParseErrorType::INVALID_TYPE);
    CHECK_UNARY(seen.empty());
    const auto tokens = nlohmann::json::parse(R"(["A", "A", "", "UNKNOWN", 1])");
    const auto saved = tokens;
    CHECK_EQ(read(tokens), ParseErrorType::INVALID_FLAG);
    const std::vector<std::string> expected = { "A", "A", "", "UNKNOWN" };
    CHECK_EQ(seen, expected);
    CHECK_EQ(tokens, saved);
    seen.clear();
    CHECK_EQ(read(nlohmann::json::parse(R"(["A", 1, "UNKNOWN"])")), ParseErrorType::INVALID_TYPE);
    REQUIRE_EQ(seen.size(), 1);
    CHECK_EQ(seen.front(), "A");
}

TEST_CASE("info_require_object separates a missing value from a wrong type")
{
    CHECK_EQ(test::to_error_code(info_require_object(nlohmann::json::object())), ParseErrorType::NONE);
    CHECK_EQ(test::to_error_code(info_require_object({ { "key", 1 } })), ParseErrorType::NONE);
    CHECK_EQ(test::to_error_code(info_require_object(nullptr)), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &value : { nlohmann::json(1), nlohmann::json(1.5), nlohmann::json(true), nlohmann::json("text"), nlohmann::json::array() }) {
        CHECK_EQ(test::to_error_code(info_require_object(value)), ParseErrorType::INVALID_TYPE);
    }
}

TEST_CASE("info_require_array separates a missing value from a wrong type")
{
    CHECK_EQ(test::to_error_code(info_require_array(nlohmann::json::array())), ParseErrorType::NONE);
    CHECK_EQ(test::to_error_code(info_require_array(nlohmann::json::parse("[1, null]"))), ParseErrorType::NONE);
    CHECK_EQ(test::to_error_code(info_require_array(nullptr)), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &value : { nlohmann::json(1), nlohmann::json(1.5), nlohmann::json(true), nlohmann::json("text"), nlohmann::json::object() }) {
        CHECK_EQ(test::to_error_code(info_require_array(value)), ParseErrorType::INVALID_TYPE);
    }
}

TEST_CASE("info_read_object_array reads elements in order and stops at the first error")
{
    std::vector<int> seen;
    const auto read = [&seen](const nlohmann::json &json) {
        seen.clear();
        return test::to_error_code(info_read_object_array(json, [&seen](const nlohmann::json &element) -> tl::expected<void, ParseErrorType> {
            const auto id = element.at("id").get<int>();
            seen.push_back(id);
            if (id < 0) {
                return tl::make_unexpected(ParseErrorType::INVALID_VALUE);
            }
            return {};
        }));
    };

    SUBCASE("every element is passed in order")
    {
        CHECK_EQ(read(nlohmann::json::parse(R"([{"id": 2}, {"id": 1}, {"id": 2}])")), ParseErrorType::NONE);
        CHECK_EQ(seen, (std::vector<int>{ 2, 1, 2 }));
    }

    SUBCASE("an empty array succeeds without calling the reader")
    {
        CHECK_EQ(read(nlohmann::json::array()), ParseErrorType::NONE);
        CHECK_UNARY(seen.empty());
    }

    SUBCASE("a non-array value is classified without calling the reader")
    {
        CHECK_EQ(read(nullptr), ParseErrorType::TOO_FEW_ARGUMENTS);
        for (const auto &value : { nlohmann::json(1), nlohmann::json("text"), nlohmann::json::object() }) {
            CHECK_EQ(read(value), ParseErrorType::INVALID_TYPE);
        }
        CHECK_UNARY(seen.empty());
    }

    SUBCASE("a non-object element stops the reading at its position")
    {
        CHECK_EQ(read(nlohmann::json::parse(R"([{"id": 1}, null, {"id": 3}])")), ParseErrorType::TOO_FEW_ARGUMENTS);
        CHECK_EQ(seen, std::vector<int>{ 1 });
        CHECK_EQ(read(nlohmann::json::parse(R"([{"id": 1}, 2, {"id": 3}])")), ParseErrorType::INVALID_TYPE);
        CHECK_EQ(seen, std::vector<int>{ 1 });
    }

    SUBCASE("an error of the reader is returned as is and stops the reading")
    {
        CHECK_EQ(read(nlohmann::json::parse(R"([{"id": 1}, {"id": -1}, {"id": 3}])")), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(seen, (std::vector<int>{ 1, -1 }));
    }
}

TEST_CASE("info_read_symbol preserves baseitem validation errors")
{
    struct InvalidSymbol {
        const char *json;
        ParseErrorType error;
    };
    const InvalidSymbol cases[] = {
        { R"(null)", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"(42)", ParseErrorType::INVALID_TYPE },
        { R"([])", ParseErrorType::INVALID_TYPE },
        { R"(true)", ParseErrorType::INVALID_TYPE },
        { R"("bad")", ParseErrorType::INVALID_TYPE },
        { R"({})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":null,"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":42,"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":true,"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":[],"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":{},"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":null,"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":42,"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":true,"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":[],"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":{},"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":"","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"!!","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"\u3042","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"!","color":"UNKNOWN"})", ParseErrorType::INVALID_FLAG },
        { R"({"character":"","color":"UNKNOWN"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"","color":42})", ParseErrorType::INVALID_VALUE },
        { R"({"character":""})", ParseErrorType::INVALID_VALUE },
    };
    for (const auto &invalid : cases) {
        CAPTURE(invalid.json);
        const auto input = nlohmann::json::parse(invalid.json);
        const auto saved = input;
        const auto result = info_read_symbol(input, SymbolReadPolicy::TYPE_AND_CHARACTER_FIRST);
        REQUIRE_UNARY_FALSE(result.has_value());
        CHECK_EQ(result.error(), invalid.error);
        CHECK_EQ(input, saved);
    }
}

TEST_CASE("info_read_symbol preserves monster validation errors")
{
    struct InvalidSymbol {
        const char *json;
        ParseErrorType error;
    };
    const InvalidSymbol cases[] = {
        { R"(null)", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"(42)", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"([])", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"(true)", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"("bad")", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":null,"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":42,"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":true,"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":[],"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":{},"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":null,"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":42,"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":true,"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":[],"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":{},"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":"","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"!!","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"\u3042","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"!","color":"UNKNOWN"})", ParseErrorType::INVALID_FLAG },
        { R"({"character":"","color":"UNKNOWN"})", ParseErrorType::INVALID_FLAG },
        { R"({"character":"","color":42})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":""})", ParseErrorType::TOO_FEW_ARGUMENTS },
    };
    for (const auto &invalid : cases) {
        CAPTURE(invalid.json);
        const auto input = nlohmann::json::parse(invalid.json);
        const auto saved = input;
        const auto result = info_read_symbol(input, SymbolReadPolicy::MONSTER_COLOR_FIRST);
        REQUIRE_UNARY_FALSE(result.has_value());
        CHECK_EQ(result.error(), invalid.error);
        CHECK_EQ(input, saved);
    }
}

TEST_CASE("info_read_symbol accepts every single byte and color token")
{
    for (const auto policy : { SymbolReadPolicy::TYPE_AND_CHARACTER_FIRST, SymbolReadPolicy::MONSTER_COLOR_FIRST }) {
        for (const auto &[name, color] : color_list) {
            CHECK_LE(color, 15);
            for (int byte = 0; byte <= 255; ++byte) {
                CAPTURE(name);
                CAPTURE(byte);
                nlohmann::json input;
                input["character"] = std::string(1, static_cast<char>(byte));
                input["color"] = std::string(name);
                const auto saved = input;
                const auto result = info_read_symbol(input, policy);
                REQUIRE_UNARY(result.has_value());
                CHECK_EQ(result->character, static_cast<char>(byte));
                CHECK_EQ(result->color, color);
                CHECK_EQ(input, saved);
            }
        }
    }
}

TEST_CASE("info_validate_version classifies missing type and unsupported versions")
{
    for (const auto &version : { nlohmann::json(1), nlohmann::json(uint64_t{ 1 }) }) {
        CHECK_UNARY(info_validate_version({ { "version", version } }, 1).has_value());
    }
    CHECK_UNARY(info_validate_version({ { "version", 3 } }, 3).has_value());
    for (const auto &root : { nlohmann::json(nullptr), nlohmann::json::array(), nlohmann::json(1) }) {
        CHECK_EQ(info_validate_version(root, 1).error(), ParseErrorType::INVALID_TYPE);
    }
    CHECK_EQ(info_validate_version(nlohmann::json::object(), 1).error(), ParseErrorType::TOO_FEW_ARGUMENTS);
    CHECK_EQ(info_validate_version({ { "version", nullptr } }, 1).error(), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &version : { nlohmann::json(1.0), nlohmann::json("1"), nlohmann::json(true), nlohmann::json::object() }) {
        CHECK_EQ(info_validate_version({ { "version", version } }, 1).error(), ParseErrorType::INVALID_TYPE);
    }
    for (const auto &version : { nlohmann::json(0), nlohmann::json(2), nlohmann::json(std::numeric_limits<uint64_t>::max()) }) {
        const nlohmann::json root{ { "version", version } };
        CHECK_EQ(info_validate_version(root, 1).error(), ParseErrorType::INVALID_VALUE);
    }
}

TEST_CASE("info_validate_version_with_message returns the same result as info_validate_version")
{
    const test::ScopedReaderState reader_state;
    const std::array<nlohmann::json, 7> roots{ {
        { { "version", 2 } },
        { { "version", 1 } },
        { { "version", "2" } },
        { { "version", nullptr } },
        nlohmann::json::object(),
        nlohmann::json::array(),
        nlohmann::json(nullptr),
    } };
    for (const auto &root : roots) {
        const auto expected = info_validate_version(root, 2);
        const auto result = info_validate_version_with_message(root, 2);
        REQUIRE_EQ(result.has_value(), expected.has_value());
        if (!result) {
            CHECK_EQ(result.error(), expected.error());
        }
    }
}

TEST_CASE("info_read_token distinguishes missing types unknown and known tokens")
{
    const std::map<std::string, int> table{ { "ZERO", 0 }, { "ONE", 1 } };
    CHECK_EQ(info_read_token(nullptr, table).error(), ParseErrorType::TOO_FEW_ARGUMENTS);
    CHECK_EQ(info_read_token(get_json_value(nlohmann::json::object(), "missing"), table).error(), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &value : { nlohmann::json(1), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
        CHECK_EQ(info_read_token(value, table).error(), ParseErrorType::INVALID_TYPE);
    }
    CHECK_EQ(info_read_token("unknown", table).error(), ParseErrorType::INVALID_FLAG);
    REQUIRE_UNARY(info_read_token("ZERO", table).has_value());
    CHECK_EQ(*info_read_token("ZERO", table), 0);
    CHECK_EQ(*info_read_token("ONE", table), 1);
    const std::unordered_map<std::string_view, int> views{ { "ONE", 1 } };
    CHECK_EQ(*info_read_token("ONE", views), 1);
    const auto lookup = [](const std::string &name) -> tl::optional<int> {
        return name == "ZERO" ? tl::optional<int>(0) : tl::nullopt;
    };
    CHECK_EQ(*info_read_token("ZERO", lookup), 0);
    CHECK_EQ(info_read_token("unknown", lookup).error(), ParseErrorType::INVALID_FLAG);
}
