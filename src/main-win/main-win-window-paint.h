#pragma once
/*!
 * @file main-win-window-paint.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ターミナルのウィンドウを描く
 */

#include "main-win/main-win-term.h"

//! ウィンドウの再描画で、ターミナルを描く
class WindowPaint {
public:
    static void paint(HWND hwnd, term_data *td, bool validate_after);
};
