/*!
 * @file test-main-win-macro-key.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief マクロ用の仮想キー表のテスト
 * @details ウィンドウは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-macro-key.h"

#define NOMINMAX
#include <windows.h>

#include <doctest/doctest.h>

TEST_CASE("Macro keys treat function keys and arrows as special")
{
    auto &macro_keys = MacroKeyTable::get_instance();
    macro_keys.load();

    CHECK_UNARY(macro_keys.is_special(static_cast<uint8_t>(VK_F1)));
    CHECK_UNARY(macro_keys.is_special(static_cast<uint8_t>(VK_LEFT)));
    CHECK_UNARY(macro_keys.is_special(static_cast<uint8_t>(VK_NUMPAD0)));
    CHECK_UNARY_FALSE(macro_keys.is_special(static_cast<uint8_t>('A')));
    CHECK_UNARY_FALSE(macro_keys.is_special(static_cast<uint8_t>(VK_ESCAPE)));
}

TEST_CASE("Macro keys ignore escape, menu letters, and modifiers")
{
    auto &macro_keys = MacroKeyTable::get_instance();
    macro_keys.load();

    CHECK_UNARY(macro_keys.is_ignored(static_cast<uint8_t>(VK_ESCAPE)));
    CHECK_UNARY(macro_keys.is_ignored(static_cast<uint8_t>('F')));
    CHECK_UNARY(macro_keys.is_ignored(static_cast<uint8_t>('W')));
    CHECK_UNARY(macro_keys.is_ignored(static_cast<uint8_t>('O')));
    CHECK_UNARY(macro_keys.is_ignored(static_cast<uint8_t>(VK_SHIFT)));
    CHECK_UNARY(macro_keys.is_ignored(static_cast<uint8_t>(VK_LMENU)));
    CHECK_UNARY_FALSE(macro_keys.is_ignored(static_cast<uint8_t>('H')));
    CHECK_UNARY_FALSE(macro_keys.is_ignored(static_cast<uint8_t>('A')));
    CHECK_UNARY_FALSE(macro_keys.is_ignored(static_cast<uint8_t>(VK_F1)));
}

#endif
