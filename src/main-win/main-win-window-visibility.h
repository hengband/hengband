#pragma once
/*!
 * @file main-win-window-visibility.h
 * @date 2026/12/10
 * @author Hourier
 * @brief サブウィンドウの表示と、キャプションからの非表示
 */

#include "main-win/main-win-term.h"

//! サブウィンドウを、メインのアクティブ変化とキャプション操作に合わせる
class SubwindowVisibility {
public:
    static void activate(HWND owner);
    static void show_or_hide(bool active);
    static void restore_when_disabled(WPARAM enabled_state);
    static bool hide_from_caption(term_data *td, WPARAM hit);
};
