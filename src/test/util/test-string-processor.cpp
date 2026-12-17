/*!
 * @file test-string-processor.cpp
 * @brief 文字列処理の汎用ユーティリティのテスト
 *
 * util/string-processor.h で宣言されている関数を検証する。
 *
 * 日本語版では多バイト文字を含む文字列の扱いが加わるため、テストを2層に分けている。
 * - 文字コードに依存しないもの (全ビルドで実行する)
 * - 多バイト文字を分断しないことの検証 (#ifdef JP)
 *
 * 多バイト文字のテストデータは test/string-helpers.h の定数を使う。
 */

#include "util/string-processor.h"

#include "system/h-basic.h"
#include "test/string-helpers.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace test;

//
// 文字コードに依存しないテスト
//

TEST_CASE("str_to_num converts a decimal string")
{
    CHECK_EQ(str_to_num<int>("123"), 123);
    CHECK_EQ(str_to_num<int>("-123"), -123);
    CHECK_EQ(str_to_num<int>("0"), 0);
}

TEST_CASE("str_to_num converts a string in the specified base")
{
    CHECK_EQ(str_to_num<int>("ff", 16), 255);
    CHECK_EQ(str_to_num<int>("1010", 2), 10);
    CHECK_EQ(str_to_num<int>("z", 36), 35);
}

TEST_CASE("str_to_num rejects a string which is not entirely a number")
{
    // 先頭の空白や + 、基数の接頭辞は解釈しない
    for (const auto *const text : { "", "12a", "12 ", " 12", "+12" }) {
        CAPTURE(text);
        CHECK_UNARY_FALSE(str_to_num<int>(text).has_value());
    }

    CHECK_UNARY_FALSE(str_to_num<int>("0x10", 16).has_value());
}

TEST_CASE("str_to_num rejects a base out of range")
{
    CHECK_UNARY_FALSE(str_to_num<int>("1", 1).has_value());
    CHECK_UNARY_FALSE(str_to_num<int>("1", 37).has_value());
}

TEST_CASE("str_to_num rejects a value which does not fit in the type")
{
    CHECK_EQ(str_to_num<uint8_t>("255"), 255);
    CHECK_UNARY_FALSE(str_to_num<uint8_t>("256").has_value());
    CHECK_UNARY_FALSE(str_to_num<uint8_t>("-1").has_value());
}

TEST_CASE("angband_strcpy copies the whole string when it fits")
{
    char buf[16] = {};
    CHECK_EQ(angband_strcpy(buf, "abc", sizeof(buf)), 3);
    CHECK_EQ(std::string_view(buf), "abc");
}

TEST_CASE("angband_strcpy truncates the string to fit the buffer")
{
    char buf[4] = {};

    // 戻り値は切り詰める前のバイト数なので、bufsize と比べて切り詰めの有無が分かる
    CHECK_EQ(angband_strcpy(buf, "abcdef", sizeof(buf)), 6);
    CHECK_EQ(std::string_view(buf), "abc");
}

TEST_CASE("angband_strcpy does not write beyond the buffer size")
{
    char buf[4] = "xyz"; // 各SUBCASEごとに作り直される

    SUBCASE("an empty source only terminates the buffer")
    {
        CHECK_EQ(angband_strcpy(buf, "", sizeof(buf)), 0);
        CHECK_UNARY(std::string_view(buf).empty());
    }

    SUBCASE("a buffer size of one writes only the terminator")
    {
        CHECK_EQ(angband_strcpy(buf, "abc", 1), 3);
        CHECK_UNARY(std::string_view(buf).empty());
    }

    SUBCASE("a buffer size of zero writes nothing")
    {
        CHECK_EQ(angband_strcpy(buf, "abc", 0), 3);
        CHECK_EQ(std::string_view(buf), "xyz");
    }
}

TEST_CASE("angband_strcpy looks only at the range of the given view")
{
    // NUL終端されていない部分ビューを渡しても、ビューの範囲を越えて読まない
    constexpr std::string_view src = "abcdef";
    char buf[16] = {};
    CHECK_EQ(angband_strcpy(buf, src.substr(0, 3), sizeof(buf)), 3);
    CHECK_EQ(std::string_view(buf), "abc");
}

TEST_CASE("angband_strcat appends to the existing string")
{
    char buf[16] = "abc";
    CHECK_EQ(angband_strcat(buf, "def", sizeof(buf)), 6);
    CHECK_EQ(std::string_view(buf), "abcdef");
}

TEST_CASE("angband_strcat truncates the appended string")
{
    char buf[5] = "abc";
    CHECK_EQ(angband_strcat(buf, "def", sizeof(buf)), 6);
    CHECK_EQ(std::string_view(buf), "abcd");
}

TEST_CASE("angband_strcat leaves the buffer untouched when it cannot append")
{
    char buf[4] = "abc";

    // バッファが既に一杯の場合
    CHECK_EQ(angband_strcat(buf, "def", sizeof(buf)), 6);
    CHECK_EQ(std::string_view(buf), "abc");

    // バッファサイズが0の場合
    CHECK_EQ(angband_strcat(buf, "def", 0), 6);
    CHECK_EQ(std::string_view(buf), "abc");
}

TEST_CASE("angband_strstr finds the first occurrence of the needle")
{
    constexpr const char *haystack = "abcabc";

    CHECK_EQ(angband_strstr(haystack, "abc"), haystack);
    CHECK_EQ(angband_strstr(haystack, "bc"), haystack + 1);
    CHECK_EQ(angband_strstr(haystack, "c"), haystack + 2);
}

TEST_CASE("angband_strstr returns nullptr when the needle is not found")
{
    constexpr const char *haystack = "abc";

    CHECK_EQ(angband_strstr(haystack, "d"), nullptr);

    // needle の方が長い場合
    CHECK_EQ(angband_strstr(haystack, "abcd"), nullptr);
    CHECK_EQ(angband_strstr("", "a"), nullptr);
}

TEST_CASE("angband_strstr returns the head of the haystack for an empty needle")
{
    constexpr const char *haystack = "abc";

    CHECK_EQ(angband_strstr(haystack, ""), haystack);
}

TEST_CASE("angband_strchr finds the first occurrence of the character")
{
    constexpr const char *str = "abcabc";
    CHECK_EQ(angband_strchr(str, 'a'), str);
    CHECK_EQ(angband_strchr(str, 'c'), str + 2);
    CHECK_EQ(angband_strchr(str, 'd'), nullptr);
    CHECK_EQ(angband_strchr("", 'a'), nullptr);
}

TEST_CASE("angband_strchr cannot find the terminating NUL")
{
    // strchr と異なり、終端のNUL文字は見つけられない
    CHECK_EQ(angband_strchr("abc", '\0'), nullptr);
}

TEST_CASE("str_find_position finds the position of the first occurrence of the needle")
{
    CHECK_EQ(str_find_position("abcabc", "bc"), 1);
    CHECK_EQ(str_find_position("abcabc", "d"), std::string_view::npos);
    CHECK_EQ(str_find_position("abc", "abcd"), std::string_view::npos);
    CHECK_EQ(str_find_position("abc", ""), 0);
}

TEST_CASE("str_find_position finds the position of the first occurrence of the character")
{
    CHECK_EQ(str_find_position("abcabc", 'c'), 2);
    CHECK_EQ(str_find_position("abcabc", 'd'), std::string_view::npos);
    CHECK_EQ(str_find_position("", 'a'), std::string_view::npos);
}

TEST_CASE("str_find_position does not search past the end of the view")
{
    // 「abc」の先頭2文字だけを対象にするので、「c」は見つからない
    constexpr std::string_view haystack = "abc";
    CHECK_EQ(str_find_position(haystack.substr(0, 2), "c"), std::string_view::npos);
    CHECK_EQ(str_find_position(haystack.substr(0, 2), 'c'), std::string_view::npos);
}

#ifdef JP
TEST_CASE("str_find_position searches bytes in a string with multibyte characters")
{
    CHECK_EQ(str_find_position(cat("a", KANJI_KAN, "b"), "b"), 1 + KANJI_KAN.length());
    CHECK_EQ(str_find_position(cat("a", KANJI_KAN, "b"), 'b'), 1 + KANJI_KAN.length());
    CHECK_EQ(str_find_position(cat("a", KANJI_KAN, KANJI_KAN), KANJI_KAN), 1);

    // 多バイト文字の先頭バイトだけが残った壊れた文字列でも、後ろの ASCII を後続のバイトとして読み飛ばさずに見つける
    CHECK_EQ(str_find_position(cat(KANJI_KAN.substr(0, 1), "b"), "b"), 1);
}
#endif

TEST_CASE("str_find tells whether the string contains the substring")
{
    // 空文字列はどの文字列にも含まれる
    for (const auto *const find : { "cde", "abcdef", "" }) {
        CAPTURE(find);
        CHECK_UNARY(str_find("abcdef", find));
    }

    CHECK_UNARY_FALSE(str_find("abcdef", "cdf"));
    CHECK_UNARY_FALSE(str_find("", "a"));
}

TEST_CASE("str_trim removes the spaces and tabs at both ends")
{
    CHECK_EQ(str_trim(" \t abc \t "), "abc");
    CHECK_EQ(str_trim("abc"), "abc");

    // 内側の空白は残る
    CHECK_EQ(str_trim(" a b "), "a b");
}

TEST_CASE("str_trim returns an empty string when the whole string is blank")
{
    CHECK_UNARY(str_trim(" \t ").empty());
    CHECK_UNARY(str_trim("").empty());
}

TEST_CASE("str_rtrim removes the spaces and tabs at the right end only")
{
    CHECK_EQ(str_rtrim(" \t abc \t "), " \t abc");
    CHECK_UNARY(str_rtrim(" \t ").empty());
    CHECK_UNARY(str_rtrim("").empty());
}

TEST_CASE("str_ltrim removes the spaces and tabs at the left end only")
{
    CHECK_EQ(str_ltrim(" \t abc \t "), "abc \t ");
    CHECK_UNARY(str_ltrim(" \t ").empty());
    CHECK_UNARY(str_ltrim("").empty());
}

TEST_CASE("str_split splits the string at the delimiter")
{
    const auto tokens = str_split("a:bb:ccc", ':');
    REQUIRE_EQ(tokens.size(), 3);
    CHECK_EQ(tokens[0], "a");
    CHECK_EQ(tokens[1], "bb");
    CHECK_EQ(tokens[2], "ccc");
}

TEST_CASE("str_split always returns at least one element")
{
    const auto without_delim = str_split("abc", ':');
    REQUIRE_EQ(without_delim.size(), 1);
    CHECK_EQ(without_delim[0], "abc");

    const auto empty = str_split("", ':');
    REQUIRE_EQ(empty.size(), 1);
    CHECK_UNARY(empty[0].empty());
}

TEST_CASE("str_split makes an empty element for each extra delimiter")
{
    const auto tokens = str_split(":a::b:", ':');
    REQUIRE_EQ(tokens.size(), 5);
    CHECK_UNARY(tokens[0].empty());
    CHECK_EQ(tokens[1], "a");
    CHECK_UNARY(tokens[2].empty());
    CHECK_EQ(tokens[3], "b");
    CHECK_UNARY(tokens[4].empty());
}

TEST_CASE("str_split trims each element when requested")
{
    const auto tokens = str_split(" a :\tb\t", ':', true);
    REQUIRE_EQ(tokens.size(), 2);
    CHECK_EQ(tokens[0], "a");
    CHECK_EQ(tokens[1], "b");
}

TEST_CASE("str_split does not pad the result up to the reserve hint")
{
    // num は領域確保のヒントであり、要素数を揃えるものではない
    const auto tokens = str_split("a:b", ':', false, 10);
    CHECK_EQ(tokens.size(), 2);
}

TEST_CASE("str_separate splits the string into chunks of the given size")
{
    const auto parts = str_separate("abcdef", 2);
    REQUIRE_EQ(parts.size(), 3);
    CHECK_EQ(parts[0], "ab");
    CHECK_EQ(parts[1], "cd");
    CHECK_EQ(parts[2], "ef");
}

TEST_CASE("str_separate puts the remainder into the last chunk")
{
    const auto parts = str_separate("abcde", 2);
    REQUIRE_EQ(parts.size(), 3);
    CHECK_EQ(parts[2], "e");
}

TEST_CASE("str_separate returns an empty vector for an empty string")
{
    const auto parts = str_separate("", 2);
    CHECK_UNARY(parts.empty());
}

TEST_CASE("str_separate gives up when it cannot take even one character")
{
    // 幅0では1文字も取り出せない。無限ループせずに打ち切る
    const auto parts = str_separate("abc", 0);
    CHECK_UNARY(parts.empty());
}

TEST_CASE("str_erase removes every specified character")
{
    CHECK_EQ(str_erase("abcabc", "a"), "bcbc");
    CHECK_EQ(str_erase("abcabc", "ac"), "bb");
    CHECK_UNARY(str_erase("abc", "abc").empty());
}

TEST_CASE("str_erase leaves the string as it is when nothing matches")
{
    CHECK_EQ(str_erase("abc", "xyz"), "abc");
    CHECK_EQ(str_erase("abc", ""), "abc");
    CHECK_UNARY(str_erase("", "abc").empty());
}

TEST_CASE("str_replace replaces every occurrence")
{
    CHECK_EQ(str_replace("abcabc", "a", "X"), "XbcXbc");
    CHECK_EQ(str_replace("abc", "abc", "X"), "X");
    CHECK_EQ(str_replace("abc", "b", ""), "ac");
}

TEST_CASE("str_replace prefers the earlier match when the matches overlap")
{
    CHECK_EQ(str_replace("aaa", "aa", "X"), "Xa");
}

TEST_CASE("str_replace leaves the string as it is when nothing matches")
{
    CHECK_EQ(str_replace("abc", "x", "y"), "abc");
    CHECK_UNARY(str_replace("", "x", "y").empty());

    // 置き換え元が空文字列なら何もしない
    CHECK_EQ(str_replace("abc", "", "X"), "abc");
}

TEST_CASE("str_substr takes the substring at the given position")
{
    constexpr std::string_view str = "abcdef";
    CHECK_EQ(str_substr(str, 2, 3), "cde");
    CHECK_EQ(str_substr(str, 2), "cdef");
    CHECK_EQ(str_substr(str), "abcdef");
}

TEST_CASE("str_substr clamps the range to the length of the string")
{
    constexpr std::string_view str = "abc";
    CHECK_EQ(str_substr(str, 1, 100), "bc");
    CHECK_UNARY(str_substr(str, 3).empty());
    CHECK_UNARY(str_substr(str, 100).empty());
    CHECK_UNARY(str_substr(str, 1, 0).empty());
}

TEST_CASE("str_substr accepts a rvalue string and a pointer to a string")
{
    CHECK_EQ(str_substr(std::string("abcdef"), 1, 2), "bc");
    CHECK_UNARY(str_substr(std::string("abc"), 100).empty());
    CHECK_EQ(str_substr("abcdef", 1, 2), "bc");
}

TEST_CASE("str_toupper converts the alphabets to upper case")
{
    CHECK_EQ(str_toupper("abcXYZ 123!"), "ABCXYZ 123!");
    CHECK_UNARY(str_toupper("").empty());
}

TEST_CASE("str_tolower converts the alphabets to lower case")
{
    CHECK_EQ(str_tolower("abcXYZ 123!"), "abcxyz 123!");
    CHECK_UNARY(str_tolower("").empty());
}

TEST_CASE("str_upcase_first converts only the first character")
{
    CHECK_EQ(str_upcase_first("abc def"), "Abc def");
    CHECK_EQ(str_upcase_first("Abc"), "Abc");
}

TEST_CASE("str_upcase_first leaves a string which does not start with an alphabet")
{
    CHECK_EQ(str_upcase_first("1abc"), "1abc");
    CHECK_EQ(str_upcase_first(" abc"), " abc");
    CHECK_UNARY(str_upcase_first("").empty());
}

TEST_CASE("extract_suffix extracts the substring from the found character")
{
    const auto found = extract_suffix("abc@def", '@');
    REQUIRE_UNARY(found.has_value());
    CHECK_EQ(*found, "@def");

    const auto at_head = extract_suffix("@abc", '@');
    REQUIRE_UNARY(at_head.has_value());
    CHECK_EQ(*at_head, "@abc");

    CHECK_UNARY_FALSE(extract_suffix("abc", '@').has_value());
    CHECK_UNARY_FALSE(extract_suffix("", '@').has_value());
}

TEST_CASE("extract_suffix extracts the substring from the found string")
{
    const auto found = extract_suffix("abcdef", "cd");
    REQUIRE_UNARY(found.has_value());
    CHECK_EQ(*found, "cdef");

    CHECK_UNARY_FALSE(extract_suffix("abcdef", "xy").has_value());

    // 空文字列は先頭で見つかる
    const auto empty_needle = extract_suffix("abc", "");
    REQUIRE_UNARY(empty_needle.has_value());
    CHECK_EQ(*empty_needle, "abc");
}

TEST_CASE("count_digits counts the digits of the value")
{
    CHECK_EQ(count_digits(0), 1);
    CHECK_EQ(count_digits(7), 1);
    CHECK_EQ(count_digits(10), 2);
    CHECK_EQ(count_digits(999), 3);
}

TEST_CASE("count_digits does not count the sign")
{
    CHECK_EQ(count_digits(-1), 1);
    CHECK_EQ(count_digits(-123), 3);
}

TEST_CASE("count_digits counts in the specified base")
{
    CHECK_EQ(count_digits(255, 16), 2);
    CHECK_EQ(count_digits(256, 16), 3);
    CHECK_EQ(count_digits(8, 2), 4);
}

TEST_CASE("count_digits returns zero for an invalid base")
{
    CHECK_EQ(count_digits(123, 1), 0);
    CHECK_EQ(count_digits(123, 0), 0);
    CHECK_EQ(count_digits(123, -1), 0);
}

TEST_CASE("hexify_upper returns the upper digit of the hexadecimal notation")
{
    CHECK_EQ(hexify_upper(0x00), '0');
    CHECK_EQ(hexify_upper(0x5a), '5');
    CHECK_EQ(hexify_upper(0xa0), 'A');
    CHECK_EQ(hexify_upper(0xff), 'F');
}

TEST_CASE("hexify_lower returns the lower digit of the hexadecimal notation")
{
    CHECK_EQ(hexify_lower(0x00), '0');
    CHECK_EQ(hexify_lower(0x5a), 'A');
    CHECK_EQ(hexify_lower(0xa9), '9');
    CHECK_EQ(hexify_lower(0xff), 'F');
}

TEST_CASE("octify returns the octal digit")
{
    CHECK_EQ(octify(0), '0');
    CHECK_EQ(octify(7), '7');

    // 8以上の値は8で割った余りを変換する
    CHECK_EQ(octify(8), '0');
    CHECK_EQ(octify(255), '7');
}

TEST_CASE("is_numeric accepts only the ASCII digits")
{
    CHECK_UNARY(is_numeric('0'));
    CHECK_UNARY(is_numeric('5'));
    CHECK_UNARY(is_numeric('9'));

    CHECK_UNARY_FALSE(is_numeric('/'));
    CHECK_UNARY_FALSE(is_numeric(':'));
    CHECK_UNARY_FALSE(is_numeric('a'));
    CHECK_UNARY_FALSE(is_numeric('\0'));
}

#ifdef JP

//
// 多バイト文字を分断しないことのテスト
//

TEST_CASE("angband_strcpy does not truncate in the middle of a multibyte character")
{
    // 「漢」と「字」の途中までしか入らない大きさのバッファに「漢字」を書き込む
    const auto str = cat(KANJI_KAN, KANJI_JI);
    std::string buf(str.length(), '\0');
    CHECK_EQ(angband_strcpy(buf.data(), str, buf.size()), str.length());
    CHECK_EQ(std::string_view(buf.data()), KANJI_KAN);
}

TEST_CASE("angband_strcpy drops a multibyte character which lacks its trailing bytes")
{
    char buf[16] = {};
    CHECK_EQ(angband_strcpy(buf, cat("a", KANJI_KAN.substr(0, 1)), sizeof(buf)), 2);
    CHECK_EQ(std::string_view(buf), "a");
}

TEST_CASE("str_substr does not split a multibyte character")
{
    const auto str = cat(KANJI_KAN, KANJI_JI);

    // 終了位置が多バイト文字の途中なので手前で区切る
    CHECK_EQ(str_substr(std::string_view(str), 0, KANJI_KAN.length() + 1), KANJI_KAN);

    // 開始位置が多バイト文字の途中なので次の文字から始める
    CHECK_EQ(str_substr(std::string_view(str), 1, str.length() - 1), KANJI_JI);
}

TEST_CASE("str_separate does not split a multibyte character")
{
    const auto parts = str_separate(cat(KANJI_KAN, KANJI_JI, "ab"), 3);
    REQUIRE_EQ(parts.size(), 3);
    CHECK_EQ(parts[0], KANJI_KAN);
    CHECK_EQ(parts[1], cat(KANJI_JI, "a"));
    CHECK_EQ(parts[2], "b");
}

TEST_CASE("str_separate gives up when the width is too small for a multibyte character")
{
    CHECK_UNARY(str_separate(KANJI_KAN, 1).empty());
}

TEST_CASE("str_toupper and str_tolower leave a multibyte character as it is")
{
    CHECK_EQ(str_tolower(cat(KANJI_KAN, "ABC")), cat(KANJI_KAN, "abc"));
    CHECK_EQ(str_toupper(cat(KANJI_KAN, "abc")), cat(KANJI_KAN, "ABC"));
}

TEST_CASE("str_erase does not erase a multibyte character")
{
    // erase_chars は1バイト文字の集合として扱うため、多バイト文字は削除されない
    const auto str = cat(KANJI_KAN, "a");

    CHECK_EQ(str_erase(str, KANJI_KAN), str);
    CHECK_EQ(str_erase(str, "a"), KANJI_KAN);
}

TEST_CASE("str_upcase_first leaves a leading multibyte character as it is")
{
    const auto str = cat(KANJI_KAN, "abc");
    CHECK_EQ(str_upcase_first(str), str);
}

TEST_CASE("string-processor accepts a multibyte character which lacks its trailing bytes")
{
    // 前半バイトだけで終わる壊れた文字列を渡しても、範囲外を読まずに処理を終える
    const auto str = cat("a", KANJI_KAN.substr(0, 1));

    // 欠けた前半バイトも多バイト文字の一部として扱い、変換の対象にしない
    CHECK_EQ(str_toupper(str), cat("A", KANJI_KAN.substr(0, 1)));
    CHECK_EQ(str_tolower(str), str);

    CHECK_EQ(str_erase(str, "x"), str);
    CHECK_UNARY(str_substr(std::string_view(str), 2).empty());
    CHECK_EQ(str_split(str, ':').size(), 1);
}

#endif
