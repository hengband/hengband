#pragma once
/*!
 * @file main-win-window-resize.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのリサイズをターミナルの寸法へ反映する
 * @details 判定は WindowResize が行う。ここは Win32 の反映だけを行う。
 */

#include "main-win/main-win-term.h"

//! リサイズメッセージを、ターミナルの寸法とサブウィンドウの表示へ反映する
class WindowResizeAction {
public:
    static bool apply(term_data *td, UINT message, WPARAM wparam, LPARAM lparam);
};
