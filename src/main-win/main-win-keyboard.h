#pragma once
/*!
 * @file main-win-keyboard.h
 * @brief キーボードの種別から、設定用の名前を決める
 * @details windows.h はここには置かない。GetKeyboardType は呼び出し側に残す。
 */

#include <string_view>

//! キーボードの種別から、設定用の名前を決める
class KeyboardName {
public:
    KeyboardName(int type, int subtype);

    std::string_view name() const;

private:
    int keyboard_type;
    int keyboard_subtype;
};
