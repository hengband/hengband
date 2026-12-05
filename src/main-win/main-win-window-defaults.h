#pragma once
/*!
 * @file main-win-window-defaults.h
 * @brief ウィンドウを作る前の、ターミナルの初期値
 * @details windows.h はここには置かない。CreateWindow は呼び出し側に残す。
 */

#include <cstdint>
#include <string_view>

//! load_prefs() より前に置く、ターミナルの初期配置
struct WindowInitialGeometry {
    std::wstring_view name{}; //!< ウィンドウ名。Windows API へは .data() で渡す
    int rows = 0;
    int cols = 0;
    bool visible = false;
    std::uint32_t margin = 0;
    std::uint32_t pos_x = 0;
    std::uint32_t pos_y = 0;
    bool position_fixed = false;
};

//! load_prefs() より後に置くスタイル。数値は符号なし整数で、cpp で WS_* と照合する
struct WindowStyle {
    unsigned long style = 0;
    unsigned long extended_style = 0;
    bool force_visible = false;
};

//! ターミナル番号から、設定を読む前と後の初期値を決める
class WindowDefaults {
public:
    explicit WindowDefaults(int index);

    WindowInitialGeometry geometry() const;
    WindowStyle style() const;

private:
    int term_index;
};
