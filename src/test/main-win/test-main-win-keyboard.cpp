/*!
 * @brief キーボード名のテスト
 * @details ウィンドウは使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-keyboard.h"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("Keyboard name is 0 unless the type is 7")
{
    const KeyboardName type_zero(0, 0x0D01);
    CHECK_EQ(std::string(type_zero.name()), std::string("0"));
    const KeyboardName type_eight(8, 0x0D01);
    CHECK_EQ(std::string(type_eight.name()), std::string("0"));
}

TEST_CASE("Keyboard name is NEC98 for Japanese PC-98 subtypes")
{
    const auto first_subtype = 0x0D01;
    const auto last_subtype = 0x0D06;
    for (auto subtype = first_subtype; subtype <= last_subtype; ++subtype) {
        const KeyboardName keyboard_name(7, subtype);
        CHECK_EQ(std::string(keyboard_name.name()), std::string("NEC98"));
    }
}

TEST_CASE("Keyboard name is JAPAN for other Japanese subtypes")
{
    const KeyboardName subtype_zero(7, 0);
    CHECK_EQ(std::string(subtype_zero.name()), std::string("JAPAN"));
    const KeyboardName before_nec(7, 0x0D00);
    CHECK_EQ(std::string(before_nec.name()), std::string("JAPAN"));
    const KeyboardName after_nec(7, 0x0D07);
    CHECK_EQ(std::string(after_nec.name()), std::string("JAPAN"));
}

#endif
