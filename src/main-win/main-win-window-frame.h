#pragma once
/*!
 * @file main-win-window-frame.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウの寸法、描画、BGM、サブウィンドウの表示
 * @details 寸法と BGM の判定は wndproc-decision が行う。ここは Win32 の反映を行う。
 */

#include "main-win/main-win-term.h"

//! リサイズメッセージを、ターミナルの寸法とサブウィンドウの表示へ反映する
class WindowResizeAction {
public:
    static bool apply(term_data *td, UINT message, WPARAM wparam, LPARAM lparam);
};

//! ウィンドウの再描画で、ターミナルを描く
class WindowPaint {
public:
    static void paint(HWND hwnd, term_data *td, bool validate_after);
};

//! アクティブの変化に合わせて、BGM を止めるか再開する
class WindowMusicFocus {
public:
    static void apply(HWND hwnd, UINT message, WPARAM wparam);
};

//! サブウィンドウを、メインのアクティブ変化とキャプション操作に合わせる
class SubwindowVisibility {
public:
    static void activate(HWND owner);
    static void show_or_hide(bool active);
    static void restore_when_disabled(WPARAM enabled_state);
    static bool hide_from_caption(term_data *td, WPARAM hit);
};
