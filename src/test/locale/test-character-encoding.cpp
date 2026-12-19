/*!
 * @file test-character-encoding.cpp
 * @brief 文字コード処理のテスト
 */

#include "locale/character-encoding.h"

#include "test/string-helpers.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <utility>
#if defined(JP) && !defined(_WIN32)
// _LIBICONV_VERSION (GNU libiconv の判定に使う) を参照するため
#include <iconv.h>
#endif

using namespace test;

TEST_CASE("utf8_next_char_byte_length returns the byte length of the first UTF-8 character")
{
    CHECK_EQ(utf8_next_char_byte_length("a"), 1);
    CHECK_EQ(utf8_next_char_byte_length("\xc2\x80"), 2);
    CHECK_EQ(utf8_next_char_byte_length("\xe3\x81\x82"), 3); // あ
    CHECK_EQ(utf8_next_char_byte_length("\xf0\x9f\x98\x80"), 4); // U+1F600
    CHECK_EQ(utf8_next_char_byte_length("\xf4\x8f\xbf\xbf"), 4); // U+10FFFF
    CHECK_EQ(utf8_next_char_byte_length(""), 0);
}

TEST_CASE("utf8_next_char_byte_length rejects invalid lead bytes, overlong forms, surrogates and values over U+10FFFF")
{
    CHECK_EQ(utf8_next_char_byte_length("\xc0\xa1"), 0); // EUC-JP の「澄」
    CHECK_EQ(utf8_next_char_byte_length("\xc1\xbf"), 0);
    CHECK_EQ(utf8_next_char_byte_length("\xe0\x9f\xbf"), 0);
    CHECK_EQ(utf8_next_char_byte_length("\xed\xa0\x80"), 0); // U+D800
    CHECK_EQ(utf8_next_char_byte_length("\xf0\x8f\xbf\xbf"), 0);
    CHECK_EQ(utf8_next_char_byte_length("\xf4\x90\x80\x80"), 0); // U+110000
    CHECK_EQ(utf8_next_char_byte_length("\xf5\x80\x80\x80"), 0);
    CHECK_EQ(utf8_next_char_byte_length("\x80"), 0);
    CHECK_EQ(utf8_next_char_byte_length("\xe3\x81"), 0);
    CHECK_EQ(utf8_next_char_byte_length("\xe3\x81:"), 0);
}

#ifdef JP

namespace {

using namespace std::string_view_literals;

constexpr std::string_view NIHON_EUC = "\xc6\xfc\xcb\xdc"; //!< 日本 (EUC-JP)
constexpr std::string_view NIHON_SJIS = "\x93\xfa\x96\x7b"; //!< 日本 (Shift_JIS)

/*
 * 第2水準漢字 (1バイト目が E0 以上)
 * 燹 の EUC-JP と 爍 の Shift_JIS は同じバイト列 (E0 A1) で、どちらの文字コードとも解釈できる
 */
constexpr std::string_view KANJI_SEN_EUC = "\xe0\xa1"; //!< 燹 (EUC-JP、Shift_JIS とも解釈できる)
constexpr std::string_view KANJI_SEN_SJIS = "\xe0\x9f"; //!< 燹 (Shift_JIS、2バイト目が 80-A0 なので Shift_JIS に限られる)
constexpr std::string_view KANJI_SHAKU_EUC = "\xe0\xa3"; //!< 爍 (EUC-JP、Shift_JIS とも解釈できる)
constexpr std::string_view KANJI_SHAKU_SJIS = "\xe0\xa1"; //!< 爍 (Shift_JIS、EUC-JP とも解釈できる)
constexpr std::string_view KANJI_YOU_EUC = "\xe0\xfe"; //!< 珱 (EUC-JP、2バイト目が FD 以上なので EUC-JP に限られる)
constexpr std::string_view KANJI_YOU_SJIS = "\xe0\xfc"; //!< 珱 (Shift_JIS、EUC-JP とも解釈できる)
constexpr std::string_view KANJI_SEN2_EUC = "\xf0\xa1"; //!< 陝 (EUC-JP、1バイト目が F0 以上なので EUC-JP に限られる)
constexpr std::string_view KANJI_SEN2_SJIS = "\xe8\x9f"; //!< 陝 (Shift_JIS)

constexpr std::string_view FULLWIDTH_TILDE_UTF8 = "\xef\xbd\x9e"; //!< ～ (U+FF5E)
constexpr std::string_view FULLWIDTH_HYPHEN_MINUS_UTF8 = "\xef\xbc\x8d"; //!< － (U+FF0D)
constexpr std::string_view HALFWIDTH_KATAKANA_UTF8 = "\xef\xbd\xb1\xef\xbd\xb2\xef\xbd\xb3"; //!< ｱｲｳ (UTF-8 では1文字3バイト)
constexpr std::string_view MS_SYMBOLS_UTF8 = "\xe2\x88\xa5\xef\xbf\xa0\xef\xbf\xa1\xef\xbf\xa2"; //!< ∥￠￡￢ (U+2225・U+FFE0・U+FFE1・U+FFE2)
constexpr std::string_view MS_SYMBOLS_EUC = "\xa1\xc2\xa1\xf1\xa1\xf2\xa2\xcc"; //!< ∥￠￡￢ (EUC-JP)
constexpr std::string_view WAVE_DASH_EUC = "\xa1\xc1"; //!< 〜 (EUC-JP。全角チルダ (～) を EUC-JP にしたもの)
constexpr std::string_view MINUS_SIGN_EUC = "\xa1\xdd"; //!< − (EUC-JP。全角ハイフン (－) を EUC-JP にしたもの)

constexpr std::string_view NIHON_UTF8 = "\xe6\x97\xa5\xe6\x9c\xac"; //!< 日本 (UTF-8)
constexpr std::string_view KANJI_SEN_UTF8 = "\xe7\x87\xb9"; //!< 燹 (UTF-8)
constexpr std::string_view KANJI_SHAKU_UTF8 = "\xe7\x88\x8d"; //!< 爍 (UTF-8)
constexpr std::string_view KANJI_YOU_UTF8 = "\xe7\x8f\xb1"; //!< 珱 (UTF-8)
constexpr std::string_view KANJI_SEN2_UTF8 = "\xe9\x99\x9d"; //!< 陝 (UTF-8)

}

TEST_CASE("guess_legacy_encoding detects EUC-JP followed by ASCII")
{
    const auto str = cat(NIHON_EUC, "abc");
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::EUC_JP);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::EUC_JP), cat(NIHON_UTF8, "abc"));
}

TEST_CASE("guess_legacy_encoding detects Shift_JIS followed by ASCII")
{
    const auto str = cat(NIHON_SJIS, "abc");
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::SHIFT_JIS);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::SHIFT_JIS), cat(NIHON_UTF8, "abc"));
}

TEST_CASE("guess_legacy_encoding detects EUC-JP surrounded by ASCII")
{
    const auto str = cat("abc", NIHON_EUC, "def");
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::EUC_JP);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::EUC_JP), cat("abc", NIHON_UTF8, "def"));
}

TEST_CASE("guess_legacy_encoding rejects EUC-JP and Shift_JIS mixed with ASCII between them")
{
    CHECK_EQ(guess_legacy_encoding(cat(NIHON_EUC, "abc", NIHON_SJIS)), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding detects Shift_JIS whose second byte is 0x80-0xA0 after a lead byte of 0xE0 or above")
{
    const auto str = cat(KANJI_SEN_SJIS, "abc");
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::SHIFT_JIS);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::SHIFT_JIS), cat(KANJI_SEN_UTF8, "abc"));
}

TEST_CASE("guess_legacy_encoding detects EUC-JP whose second byte is 0xFD or above after a lead byte of 0xE0 or above")
{
    const auto str = cat(KANJI_YOU_EUC, "abc");
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::EUC_JP);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::EUC_JP), cat(KANJI_YOU_UTF8, "abc"));
}

TEST_CASE("guess_legacy_encoding defers ambiguous characters and decides by a following Shift_JIS character")
{
    const auto str = cat(KANJI_SHAKU_SJIS, KANJI_YOU_SJIS, KANJI_SEN_SJIS);
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::SHIFT_JIS);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::SHIFT_JIS), cat(KANJI_SHAKU_UTF8, KANJI_YOU_UTF8, KANJI_SEN_UTF8));
}

TEST_CASE("guess_legacy_encoding defers ambiguous characters and decides by a following EUC-JP character")
{
    const auto str = cat(KANJI_SEN_EUC, KANJI_SHAKU_EUC, NIHON_EUC);
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::EUC_JP);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::EUC_JP), cat(KANJI_SEN_UTF8, KANJI_SHAKU_UTF8, NIHON_UTF8));
}

TEST_CASE("guess_legacy_encoding detects EUC-JP whose lead byte is 0xF0 or above")
{
    const auto str = cat(KANJI_SEN2_EUC, "abc");
    CHECK_EQ(guess_legacy_encoding(str), CharacterEncoding::EUC_JP);
    CHECK_EQ(legacy_to_sys(str, CharacterEncoding::EUC_JP), cat(KANJI_SEN2_UTF8, "abc"));
}

TEST_CASE("guess_legacy_encoding does not treat Shift_JIS user-defined characters as Shift_JIS")
{
    // 1バイト目が F0 以上の Shift_JIS (ユーザー定義文字・IBM 拡張文字) は、内部の文字コードが EUC-JP だった旧版が
    // Shift_JIS のデータを読むのに使っていた変換で EUC-JP にできなかったので、Shift_JIS とみなさない (guess_legacy_encoding() を参照)
    CHECK_EQ(guess_legacy_encoding(cat(NIHON_SJIS, "\xf0\x40")), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding treats lead byte 0xF0 or above with second byte 0xA1 or above as EUC-JP")
{
    // Shift_JIS のユーザー定義文字とも読めるが EUC-JP とみなすので、後に Shift_JIS が続くと壊れた文字列になる
    CHECK_EQ(guess_legacy_encoding(cat(KANJI_SEN2_EUC, KANJI_SEN2_SJIS)), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding does not treat Shift_JIS IBM extended characters as EUC-JP")
{
    // 髙 (Shift_JIS の IBM 拡張文字 FB FC) の1バイト目は EUC-JP の JIS X 0208 の範囲外なので、EUC-JP とみなさない
    CHECK_EQ(guess_legacy_encoding(cat("\xfb\xfc", KANJI_SEN_EUC)), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding returns UNKNOWN for string with ambiguous characters only")
{
    CHECK_EQ(guess_legacy_encoding(cat(KANJI_SEN_EUC, "abc", KANJI_SHAKU_EUC)), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding returns UNKNOWN for string ending with a lead byte")
{
    CHECK_EQ(guess_legacy_encoding(cat(NIHON_EUC, "\xc6")), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding returns UNKNOWN for ASCII-only string")
{
    CHECK_EQ(guess_legacy_encoding("abc"), CharacterEncoding::UNKNOWN);
}

TEST_CASE("guess_legacy_encoding returns UNKNOWN for empty string")
{
    CHECK_EQ(guess_legacy_encoding(""), CharacterEncoding::UNKNOWN);
}

TEST_CASE("utf8_to_sys keeps the characters which EUC-JP-MS and EUC-JP map differently")
{
    // ∥￠￡￢ (EUC-JP-MS で読んだ旧版の EUC-JP の A1C2・A1F1・A1F2・A2CC)
    CHECK_EQ(utf8_to_sys(MS_SYMBOLS_UTF8), MS_SYMBOLS_UTF8);
}

TEST_CASE("utf8_to_sys keeps fullwidth tilde and hyphen-minus")
{
    CHECK_EQ(utf8_to_sys(cat(FULLWIDTH_TILDE_UTF8, FULLWIDTH_HYPHEN_MINUS_UTF8)), cat(FULLWIDTH_TILDE_UTF8, FULLWIDTH_HYPHEN_MINUS_UTF8));
}

TEST_CASE("sys_to_utf8 keeps half-width katakana")
{
    CHECK_EQ(sys_to_utf8(HALFWIDTH_KATAKANA_UTF8), HALFWIDTH_KATAKANA_UTF8);
}

TEST_CASE("sys_to_utf8 and utf8_to_sys convert an empty string to an empty string")
{
    CHECK_EQ(sys_to_utf8(""sv), ""sv);
    CHECK_EQ(utf8_to_sys(""sv), ""sv);
}

TEST_CASE("utf8_to_sys rejects a string with an embedded NUL")
{
    // 途中の '\0' より後ろが黙って欠けないよう、不正な入力として変換しない
    CHECK_UNARY_FALSE(utf8_to_sys("a\0b"sv).has_value());
}

// utf8_to_euc() は、旧版のファイルの名前とムービーの通信 (EUC-JP) に使う
TEST_CASE("utf8_to_euc converts fullwidth tilde and hyphen-minus to wave dash and minus sign")
{
    CHECK_EQ(utf8_to_euc(cat(FULLWIDTH_TILDE_UTF8, FULLWIDTH_HYPHEN_MINUS_UTF8)), cat(WAVE_DASH_EUC, MINUS_SIGN_EUC));
}

TEST_CASE("utf8_to_euc converts fullwidth tilde after an embedded NUL")
{
    // 途中に '\0' があっても、文字列の長さの範囲はすべて置き換えてから変換する
    CHECK_EQ(utf8_to_euc(cat("a\0"sv, FULLWIDTH_TILDE_UTF8)), cat("a\0"sv, WAVE_DASH_EUC));
}

TEST_CASE("utf8_to_euc converts an empty string to an empty string")
{
    CHECK_EQ(utf8_to_euc(""sv), ""sv);
}

TEST_CASE("utf8_to_euc rejects a truncated UTF-8 character")
{
    constexpr std::pair<std::string_view, std::string_view> truncated_chars[] = {
        { "E3", "\xe3"sv },
        { "E3 81", "\xe3\x81"sv },
        { "F0 9F", "\xf0\x9f"sv },
        { "F0 9F 98", "\xf0\x9f\x98"sv },
    };

    for (const auto &[label, truncated] : truncated_chars) {
        CAPTURE(label);

        // 文字の途中で終わる文字列は、黙って捨てずに変換の失敗とする
        CHECK_UNARY_FALSE(utf8_to_euc(truncated).has_value());
        CHECK_UNARY_FALSE(utf8_to_euc(cat(truncated, "\0"sv)).has_value());
    }
}

// musl の iconv は EUC-JP に無い文字を '*' にして成功するので、失敗する iconv (glibc・GNU libiconv) と Windows の 20932 だけで確かめる
#if defined(_WIN32) || defined(__GLIBC__) || defined(_LIBICONV_VERSION)
TEST_CASE("utf8_to_euc rejects a character missing from EUC-JP and converts the next string")
{
    // EUC-JP に無い文字 (U+1F600) は変換の失敗とし、失敗の後も次の変換はできる
    CHECK_UNARY_FALSE(utf8_to_euc("\xf0\x9f\x98\x80"sv).has_value());
    CHECK_EQ(utf8_to_euc(NIHON_UTF8), NIHON_EUC);
}
#endif

TEST_CASE("utf8_to_euc replaces JIS X 0212 characters with question marks")
{
    // é (UTF-8 で2バイト) は EUC-JP では JIS X 0212 の3バイト (8F AB B1) になり、正しく表示できないので '?' に置き換える
    CHECK_EQ(utf8_to_euc(cat("a\xc3\xa9"sv, "b")), "a?b"sv);
}

// Windows の 20932 と macOS の libiconv は C1 制御文字を EUC-JP に変換できず、utf8_to_euc() が失敗するので、glibc の iconv だけで確かめる
#ifdef __GLIBC__
TEST_CASE("utf8_to_euc keeps C1 control characters which iconv converts into one byte")
{
    // glibc の iconv の EUC-JP は U+0085 を 1 バイトの 85 にする。後ろの文字を 2 バイト目とみなして '?' にしない
    CHECK_EQ(utf8_to_euc(cat("\xc2\x85"sv, "a")), "\x85\x61"sv); // 61 は 'a'
    CHECK_EQ(utf8_to_euc("\xc2\x85\xe6\x97\xa5\xe6\x9c\xac"sv), cat("\x85"sv, NIHON_EUC)); // U+0085 と「日本」
}
#endif

TEST_CASE("utf8_to_sys and sys_to_utf8 reject invalid UTF-8 when the system encoding is UTF-8")
{
    CHECK_UNARY_FALSE(utf8_to_sys("\xff"sv).has_value());
    CHECK_UNARY_FALSE(sys_to_utf8("\xe3\x81"sv).has_value());
    CHECK_UNARY_FALSE(sys_to_utf8(NIHON_EUC).has_value());
}

TEST_CASE("legacy_to_sys converts Shift_JIS half-width katakana into UTF-8")
{
    CHECK_EQ(legacy_to_sys("\xb1\xb2\xb3"sv, CharacterEncoding::SHIFT_JIS), HALFWIDTH_KATAKANA_UTF8);
}

TEST_CASE("legacy_to_sys converts EUC-JP half-width katakana into UTF-8")
{
    CHECK_EQ(legacy_to_sys("\x8e\xb1\x8e\xb2\x8e\xb3"sv, CharacterEncoding::EUC_JP), HALFWIDTH_KATAKANA_UTF8);

    // 半角カナの範囲の両端 (8E A1 の「｡」と 8E DF の「ﾟ」)
    CHECK_EQ(legacy_to_sys("\x8e\xa1\x8e\xdf"sv, CharacterEncoding::EUC_JP), "\xef\xbd\xa1\xef\xbe\x9f"sv);
}

TEST_CASE("legacy_to_sys fails on a string broken in the given encoding")
{
    CHECK_UNARY_FALSE(legacy_to_sys(cat(NIHON_EUC, "\xc6"), CharacterEncoding::EUC_JP).has_value());

    // EUC-JP の 80-A0 (8E・8F を除く) は C1 制御文字として変換せず、失敗とする
    CHECK_UNARY_FALSE(legacy_to_sys("\x8a"sv, CharacterEncoding::EUC_JP).has_value());
    CHECK_UNARY_FALSE(legacy_to_sys("a\xa0"sv, CharacterEncoding::EUC_JP).has_value());

    // EUC-JP の 3 バイトの文字の先頭 (8F) で終わる文字列と、Shift_JIS の 80 は、C1 制御文字として変換せず、失敗とする
    CHECK_UNARY_FALSE(legacy_to_sys(cat(NIHON_EUC, "\x8f"), CharacterEncoding::EUC_JP).has_value());
    CHECK_UNARY_FALSE(legacy_to_sys(cat(NIHON_SJIS, "\x80"), CharacterEncoding::SHIFT_JIS).has_value());

    // EUC-JP の 2 バイト目が A1 未満の並びは、JIS X 0212 の文字として読まず、失敗とする
    CHECK_UNARY_FALSE(legacy_to_sys(cat(NIHON_EUC, "\xc6:"), CharacterEncoding::EUC_JP).has_value());
}

TEST_CASE("guess_convert_to_system_encoding keeps UTF-8 and converts a legacy encoding when the system encoding is UTF-8")
{
    auto utf8 = cat("a", NIHON_UTF8);
    CHECK_EQ(guess_convert_to_system_encoding(utf8.data(), static_cast<int>(utf8.size() + 1)), utf8.length());
    CHECK_EQ(utf8, cat("a", NIHON_UTF8));

    // 変換で長くなるので、変換後の長さが収まるバッファを用意する
    std::string buf(16, '\0');
    const auto euc = cat("a", NIHON_EUC);
    std::copy(euc.begin(), euc.end(), buf.begin());
    CHECK_EQ(guess_convert_to_system_encoding(buf.data(), static_cast<int>(buf.size())), 7);
    CHECK_EQ(std::string_view(buf.data()), cat("a", NIHON_UTF8));

    // std::string で受ける形は、変換で長くなってもバッファの大きさに縛られない
    CHECK_EQ(guess_convert_to_system_encoding(euc), cat("a", NIHON_UTF8));
    CHECK_EQ(guess_convert_to_system_encoding(cat("a", NIHON_UTF8)), cat("a", NIHON_UTF8));

#ifdef _WIN32
    // 旧版の Windows 版と同じく、Shift_JIS として読める文字列は推定せずに Shift_JIS として読む
    // (EUC-JP の「澄」(C0 A1) も、半角カナの「ﾀ｡」になる)
    CHECK_EQ(guess_convert_to_system_encoding(std::string("\xc0\xa1")), "\xef\xbe\x80\xef\xbd\xa1"sv);
    CHECK_EQ(guess_convert_to_system_encoding(std::string("\xb1\xb2")), "\xef\xbd\xb1\xef\xbd\xb2"sv); // ｱｲ
    CHECK_EQ(guess_convert_to_system_encoding(cat(KANJI_SHAKU_SJIS, "abc", KANJI_YOU_SJIS)), cat(KANJI_SHAKU_UTF8, "abc", KANJI_YOU_UTF8));
#else
    // EUC-JP の「澄」(C0 A1) は UTF-8 とみなさずに変換する
    CHECK_EQ(guess_convert_to_system_encoding(std::string("\xc0\xa1")), "\xe6\xbe\x84"sv);

    // 推定できない文字列は EUC-JP として読む
    CHECK_EQ(guess_convert_to_system_encoding(cat(KANJI_SEN_EUC, "abc", KANJI_SHAKU_EUC)), cat(KANJI_SEN_UTF8, "abc", KANJI_SHAKU_UTF8));
#endif
}

TEST_CASE("legacy_to_sys_replacing_invalid replaces bytes which cannot be read with question marks")
{
    // 末尾で欠けた文字
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat(NIHON_EUC, "\xc6"), CharacterEncoding::EUC_JP), cat(NIHON_UTF8, "?"));
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat(NIHON_SJIS, "\x93"), CharacterEncoding::SHIFT_JIS), cat(NIHON_UTF8, "?"));

    // EUC-JP の 80-A0 (8E・8F を除く) は読めないバイトとし、後ろの文字は変換を続ける
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\x8a", NIHON_EUC), CharacterEncoding::EUC_JP), cat("?", NIHON_UTF8));
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\x8f", "a", NIHON_EUC), CharacterEncoding::EUC_JP), cat("?a", NIHON_UTF8));
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\x80", NIHON_SJIS), CharacterEncoding::SHIFT_JIS), cat("?", NIHON_UTF8));
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat(NIHON_EUC, "\xc6:"), CharacterEncoding::EUC_JP), cat(NIHON_UTF8, "?:"));
    CHECK_EQ(legacy_to_sys_replacing_invalid("\x8f\xb0:"sv, CharacterEncoding::EUC_JP), "??:");

    // 8E の後ろが半角カナ (A1-DF) でなければ 8E だけを読めないバイトとし、後ろの 2 バイト (E0 A1 の「燹」) は文字として読む
    CHECK_EQ(legacy_to_sys_replacing_invalid("\x8e\xe0\xa1:"sv, CharacterEncoding::EUC_JP), "?\xe7\x87\xb9:"sv);

    // 割り当ての無い 2 バイト (A9 B0) はまとめて 1 つの '?' にし、B0 を次の A1 と組んで「亜」(B0 A1) と読まない。
    // 後ろの A1 は続きとして読めないバイトが続くので、A1 だけを '?' にする
    CHECK_EQ(legacy_to_sys_replacing_invalid("\xa9\xb0\xa1:"sv, CharacterEncoding::EUC_JP), "??:");

    // 長い文字列も、途中で区切って調べた境界で文字を取り違えずに変換する
    std::string long_euc;
    std::string long_sys;
    for (auto i = 0; i < 300; i++) {
        long_euc.append(cat("a", NIHON_EUC));
        long_sys.append(cat("a", NIHON_UTF8));
    }

    CHECK_EQ(legacy_to_sys(long_euc, CharacterEncoding::EUC_JP), long_sys);
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat(long_euc, "\xc6:"), CharacterEncoding::EUC_JP), cat(long_sys, "?:"));

#ifdef _WIN32
    // Windows の 20932 は JIS X 0212 の文字 (8F B0 A1 の「丂」) を読めないので、3 バイトを 1 つの '?' にする
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\x8f\xb0\xa1", NIHON_EUC), CharacterEncoding::EUC_JP), cat("?", NIHON_UTF8));
#endif

    // 文字の割り当てられていない文字は、後ろのバイトを次の文字と組んで別の文字として読まないよう、文字全体を 1 つの '?' にする
    // (JIS X 0212 の 8F A1 A1、JIS X 0208 の A9 A1、CP932 の 85 40)
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\x8f\xa1\xa1", NIHON_EUC), CharacterEncoding::EUC_JP), cat("?", NIHON_UTF8));
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\xa9\xa1", NIHON_EUC), CharacterEncoding::EUC_JP), cat("?", NIHON_UTF8));
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat("\x85\x40", NIHON_SJIS), CharacterEncoding::SHIFT_JIS), cat("?", NIHON_UTF8));

    // Shift_JIS の 2 バイト目は 40-7E (ASCII の文字と同じ値) のこともあるので、割り当てのない先頭バイトの後ろの "A" (41) も文字の一部とする
    CHECK_EQ(legacy_to_sys_replacing_invalid("\x85"
                                             "Abc"sv,
                 CharacterEncoding::SHIFT_JIS),
        "?bc");

    // UTF-8 の文字列は、UTF-8 として読めないバイトを置き換える
    CHECK_EQ(legacy_to_sys_replacing_invalid(cat(NIHON_UTF8, "\xff\xe6"), CharacterEncoding::UTF_8), cat(NIHON_UTF8, "??"));
    CHECK_EQ(legacy_to_sys_replacing_invalid(NIHON_UTF8, CharacterEncoding::UTF_8), NIHON_UTF8);
    CHECK_EQ(legacy_to_sys_replacing_invalid("\xc0\xa1"sv, CharacterEncoding::US_ASCII), "??");
}

TEST_CASE("legacy_to_sys_replacing_invalid reads a string in an unknown encoding as the encoding of the old versions")
{
    // EUC-JP とも Shift_JIS とも読める文字列は、旧版の内部の文字コード (Windows 版は Shift_JIS、Unix 系は EUC-JP) として読む
#ifdef _WIN32
    const auto str = cat(KANJI_SHAKU_SJIS, "abc", KANJI_YOU_SJIS);
    const auto expected = cat(KANJI_SHAKU_UTF8, "abc", KANJI_YOU_UTF8);
#else
    const auto str = cat(KANJI_SEN_EUC, "abc", KANJI_SHAKU_EUC);
    const auto expected = cat(KANJI_SEN_UTF8, "abc", KANJI_SHAKU_UTF8);
#endif
    REQUIRE_EQ(guess_legacy_encoding(str), CharacterEncoding::UNKNOWN);
    CHECK_EQ(legacy_to_sys_replacing_invalid(str, CharacterEncoding::UNKNOWN), expected);
}

TEST_CASE("legacy_to_sys returns a string in an unknown encoding as is")
{
    CHECK_EQ(legacy_to_sys(NIHON_EUC, CharacterEncoding::UNKNOWN), NIHON_EUC);
}

TEST_CASE("legacy_to_sys reads EUC-JP as EUC-JP-MS like the old versions built with euc-jp-ms")
{
    // 旧版は文字列リテラルを euc-jp-ms で変換したので、全角チルダ (～) は A1 C1、全角ハイフンマイナス (－) は A1 DD になっている。
    // iconv が EUC-JP-MS を持たない環境でも、EUC-JP-MS で読んだ文字になる
    CHECK_EQ(legacy_to_sys(WAVE_DASH_EUC, CharacterEncoding::EUC_JP), FULLWIDTH_TILDE_UTF8);
    CHECK_EQ(legacy_to_sys(MINUS_SIGN_EUC, CharacterEncoding::EUC_JP), FULLWIDTH_HYPHEN_MINUS_UTF8);
    CHECK_EQ(legacy_to_sys(MS_SYMBOLS_EUC, CharacterEncoding::EUC_JP), MS_SYMBOLS_UTF8);
}

TEST_CASE("normalize_to_ms_characters replaces characters which EUC-JP and EUC-JP-MS read differently")
{
    // 波ダッシュ (U+301C)・マイナス記号 (U+2212) は、同梱のデータと同じ全角チルダ・全角ハイフンマイナスにする
    std::string str = cat("a", "\xe3\x80\x9c", NIHON_UTF8, "\xe2\x88\x92", "b");
    normalize_to_ms_characters(str);
    CHECK_EQ(str, cat("a", FULLWIDTH_TILDE_UTF8, NIHON_UTF8, FULLWIDTH_HYPHEN_MINUS_UTF8, "b"));

    // 双柱 (U+2016)・セント記号・ポンド記号・否定記号は、∥￠￡￢ にする
    std::string symbols = "\xe2\x80\x96\xc2\xa2\xc2\xa3\xc2\xac";
    normalize_to_ms_characters(symbols);
    CHECK_EQ(symbols, MS_SYMBOLS_UTF8);

    // もともと EUC-JP-MS で読んだ文字は変えない
    std::string ms = cat(FULLWIDTH_TILDE_UTF8, FULLWIDTH_HYPHEN_MINUS_UTF8, MS_SYMBOLS_UTF8);
    normalize_to_ms_characters(ms);
    CHECK_EQ(ms, cat(FULLWIDTH_TILDE_UTF8, FULLWIDTH_HYPHEN_MINUS_UTF8, MS_SYMBOLS_UTF8));
}

TEST_CASE("utf8_to_euc_keeping_width converts each character into as many EUC-JP bytes as its display width")
{
    CHECK_EQ(utf8_to_euc_keeping_width(cat("a", NIHON_UTF8)), cat("a", NIHON_EUC));

    // 半角カナは EUC-JP でも 2 バイト (8E xx)、全角チルダは EUC-JP の波ダッシュ (A1 C1) になる
    CHECK_EQ(utf8_to_euc_keeping_width(HALFWIDTH_KATAKANA_UTF8), "\x8e\xb1\x8e\xb2\x8e\xb3"sv);
    CHECK_EQ(utf8_to_euc_keeping_width(FULLWIDTH_TILDE_UTF8), WAVE_DASH_EUC);

    // EUC-JP に無い文字 (U+1F600) と JIS X 0212 の文字 (é) は、2 桁のまま「？」(A1 A9) にする
    CHECK_EQ(utf8_to_euc_keeping_width("\xf0\x9f\x98\x80"sv), "\xa1\xa9"sv);
    CHECK_EQ(utf8_to_euc_keeping_width(cat("a", "\xc3\xa9", "b")), cat("a", "\xa1\xa9", "b"));

    // UTF-8 として読めないバイトは 1 バイトずつ '?' にする
    CHECK_EQ(utf8_to_euc_keeping_width("a\xff\xe3\x81"sv), "a???"sv);
}

#else

TEST_CASE("utf8_to_sys returns the input as is in the English version")
{
    CHECK_EQ(utf8_to_sys(std::string_view("abc")), std::string_view("abc"));
}

#endif
