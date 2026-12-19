#include "util/int-char-converter.h"
#include <doctest/doctest.h>
#include <initializer_list>

TEST_CASE("I2AD continues the labels with digits after z")
{
    CHECK_EQ(I2AD(0), 'a');
    CHECK_EQ(I2AD(25), 'z');
    CHECK_EQ(I2AD(26), '0');
    CHECK_EQ(I2AD(31), '5');
}

TEST_CASE("AD2I turns the labels of I2AD back into the positions")
{
    for (auto i = 0; i < AD_LABEL_COUNT; i++) {
        CHECK_EQ(AD2I(I2AD(i)), i);
    }

    CHECK_UNARY_FALSE(AD2I(I2AD(AD_LABEL_COUNT)));
}

TEST_CASE("AD2I returns nullopt for characters that are not labels")
{
    // '0' より前・'9' と 'a' の間・'z' より後の記号、大文字、制御文字、0x80 以上のバイトは、どれもラベルではない
    for (const auto ch : { '%', '!', '/', ':', '@', '[', '`', '{', '~', 'A', 'Z', ' ', '\r', '\x80', '\xff' }) {
        CAPTURE(static_cast<int>(static_cast<unsigned char>(ch)));
        CHECK_UNARY_FALSE(AD2I(ch));
    }
}

TEST_CASE("I2AU continues the labels with capital letters after z")
{
    CHECK_EQ(I2AU(0), 'a');
    CHECK_EQ(I2AU(25), 'z');
    CHECK_EQ(I2AU(26), 'A');
    CHECK_EQ(I2AU(51), 'Z');
}

TEST_CASE("AU2I turns the labels of I2AU back into the positions")
{
    // ラベルは a〜z・A〜Z の 52 個
    for (auto i = 0; i < 26 + 26; i++) {
        CHECK_EQ(AU2I(I2AU(i)), i);
    }
}

TEST_CASE("AU2I returns nullopt for characters that are not labels")
{
    // 'A' より前・'Z' と 'a' の間・'z' より後の記号、数字、制御文字、0x80 以上のバイトは、どれもラベルではない
    for (const auto ch : { '@', '[', '`', '{', '~', '0', '9', ' ', '\r', '\x80', '\xff' }) {
        CAPTURE(static_cast<int>(static_cast<unsigned char>(ch)));
        CHECK_UNARY_FALSE(AU2I(ch));
    }
}
