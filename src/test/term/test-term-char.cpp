/*!
 * @file test-term-char.cpp
 * @brief 画面の1マスに置かれる文字のテスト
 */

#include "term/term-char.h"

#include <doctest/doctest.h>

TEST_CASE("TermChar holds a single byte character")
{
    const auto ch = TermChar::from_byte('a');
    CHECK_EQ(ch.view(), "a");
    CHECK_EQ(ch.front(), 'a');
    CHECK_UNARY_FALSE(ch.is_wide_lead());
    CHECK_UNARY_FALSE(ch.is_wide_trail());

    // タイルの番号 (最上位ビットの立ったバイト) も1バイトの文字として持つ
    const auto tile = TermChar::from_byte('\x81');
    CHECK_EQ(tile.view(), "\x81");
    CHECK_UNARY_FALSE(tile.is_wide_lead());

    // NUL も長さ1の文字として持つ
    CHECK_EQ(TermChar::from_byte('\0').view(), std::string_view("\0", 1));

    // 既定の文字は NUL
    CHECK_EQ(TermChar(), TermChar::from_byte('\0'));
}

TEST_CASE("TermChar holds the whole wide character in the lead cell")
{
    const auto ch = TermChar::wide("\xb0\xa1");
    CHECK_EQ(ch.view(), "\xb0\xa1");
    CHECK_EQ(ch.front(), '\xb0');
    CHECK_UNARY(ch.is_wide_lead());
    CHECK_UNARY_FALSE(ch.is_wide_trail());

    // 4バイトまで持ち、超える部分は捨てる
    CHECK_EQ(TermChar::wide("\xf0\x9f\x98\x80").view(), "\xf0\x9f\x98\x80");
    CHECK_EQ(TermChar::wide("\xf0\x9f\x98\x80\x80").view(), "\xf0\x9f\x98\x80");
}

TEST_CASE("TermChar of the trail cell of a wide character has no bytes")
{
    const auto ch = TermChar::wide_trail();
    CHECK_UNARY(ch.view().empty());
    CHECK_EQ(ch.front(), '\0');
    CHECK_UNARY(ch.is_wide_trail());
    CHECK_UNARY_FALSE(ch.is_wide_lead());
}

TEST_CASE("TermChar compares the kind as well as the bytes")
{
    CHECK_EQ(TermChar::wide("\xb0\xa1"), TermChar::wide("\xb0\xa1"));
    CHECK_NE(TermChar::wide("\xb0\xa1"), TermChar::wide("\xb0\xa2"));
    CHECK_NE(TermChar::wide("a"), TermChar::from_byte('a'));
    CHECK_NE(TermChar::wide_trail(), TermChar::wide(""));
}
