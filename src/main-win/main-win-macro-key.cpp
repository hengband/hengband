/*!
 * @file main-win-macro-key.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief マクロにする仮想キーと、修飾があってもマクロにしない仮想キー
 */

#include "main-win/main-win-macro-key.h"

#include <array>

#define NOMINMAX
#include <windows.h>

namespace {

//! マクロの対象にする仮想キーコード
constexpr std::array<uint8_t, 77> special_key_codes = {
    VK_CLEAR,
    VK_PAUSE,
    VK_CAPITAL,
    VK_KANA,
    VK_JUNJA,
    VK_FINAL,
    VK_KANJI,
    VK_CONVERT,
    VK_NONCONVERT,
    VK_ACCEPT,
    VK_MODECHANGE,
    VK_PRIOR,
    VK_NEXT,
    VK_END,
    VK_HOME,
    VK_LEFT,
    VK_UP,
    VK_RIGHT,
    VK_DOWN,
    VK_SELECT,
    VK_PRINT,
    VK_EXECUTE,
    VK_SNAPSHOT,
    VK_INSERT,
    VK_DELETE,
    VK_HELP,
    VK_APPS,
    VK_NUMPAD0,
    VK_NUMPAD1,
    VK_NUMPAD2,
    VK_NUMPAD3,
    VK_NUMPAD4,
    VK_NUMPAD5,
    VK_NUMPAD6,
    VK_NUMPAD7,
    VK_NUMPAD8,
    VK_NUMPAD9,
    VK_MULTIPLY,
    VK_ADD,
    VK_SEPARATOR,
    VK_SUBTRACT,
    VK_DECIMAL,
    VK_DIVIDE,
    VK_F1,
    VK_F2,
    VK_F3,
    VK_F4,
    VK_F5,
    VK_F6,
    VK_F7,
    VK_F8,
    VK_F9,
    VK_F10,
    VK_F11,
    VK_F12,
    VK_F13,
    VK_F14,
    VK_F15,
    VK_F16,
    VK_F17,
    VK_F18,
    VK_F19,
    VK_F20,
    VK_F21,
    VK_F22,
    VK_F23,
    VK_F24,
    VK_NUMLOCK,
    VK_SCROLL,
    VK_ATTN,
    VK_CRSEL,
    VK_EXSEL,
    VK_EREOF,
    VK_PLAY,
    VK_ZOOM,
    VK_NONAME,
    VK_PA1,
};

//! 修飾があってもマクロにしない仮想キーコード。メニュー文字を含む
constexpr std::array<uint8_t, 17> ignored_key_codes = {
    VK_ESCAPE,
    VK_TAB,
    VK_SPACE,
    'F',
    'W',
    'O',
    VK_SHIFT,
    VK_CONTROL,
    VK_MENU,
    VK_LWIN,
    VK_RWIN,
    VK_LSHIFT,
    VK_RSHIFT,
    VK_LCONTROL,
    VK_RCONTROL,
    VK_LMENU,
    VK_RMENU,
};

}

MacroKeyTable MacroKeyTable::instance;

/*!
 * @brief 共有しているマクロ用の仮想キーを返す
 * @return プロセスに 1 つある表
 */
MacroKeyTable &MacroKeyTable::get_instance()
{
    return instance;
}

/*!
 * @brief 仮想キーコードの一覧から、判定用の表を埋める
 * @details 起動時に1回呼ぶ。一覧に無いキーは、マクロの対象にも無視するキーにもしない。
 */
void MacroKeyTable::load()
{
    for (const auto virtual_key : special_key_codes) {
        this->special_key_flags[virtual_key] = true;
    }

    for (const auto virtual_key : ignored_key_codes) {
        this->ignored_key_flags[virtual_key] = true;
    }
}

/*!
 * @brief 仮想キーをマクロの対象にするか
 * @param virtual_key 仮想キー
 * @return 対象なら true
 */
bool MacroKeyTable::is_special(const uint8_t virtual_key) const
{
    return this->special_key_flags[virtual_key];
}

/*!
 * @brief 修飾キーがあってもマクロにしないか
 * @param virtual_key 仮想キー
 * @return マクロにしないなら true
 */
bool MacroKeyTable::is_ignored(const uint8_t virtual_key) const
{
    return this->ignored_key_flags[virtual_key];
}
