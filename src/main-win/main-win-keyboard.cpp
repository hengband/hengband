/*!
 * @file main-win-keyboard.cpp
 * @brief キーボードの種別から、設定用の名前を決める
 */

#include "main-win/main-win-keyboard.h"

/*!
 * @brief キーボードの種別と副種別を覚える
 * @param type GetKeyboardType(0) の値
 * @param subtype GetKeyboardType(1) の値。種別が 7 でなければ名前には使わない
 */
KeyboardName::KeyboardName(int type, int subtype)
    : keyboard_type(type)
    , keyboard_subtype(subtype)
{
}

/*!
 * @brief 設定用のキーボード名を返す
 * @return 種別が 7 でなければ "0"。日本語配列の PC-98 は "NEC98"、それ以外は "JAPAN"
 * @details 指す文字は静的なリテラルなので、呼び出し側の string_view にそのまま渡せる。
 */
std::string_view KeyboardName::name() const
{
    if (this->keyboard_type != 7) {
        return "0";
    }

    switch (this->keyboard_subtype) {
    case 0x0D01:
    case 0x0D02:
    case 0x0D03:
    case 0x0D04:
    case 0x0D05:
    case 0x0D06:
        // NEC PC-98x1
        return "NEC98";
    default:
        // PC/AT
        return "JAPAN";
    }
}
