#pragma once
/*!
 * @file main-win-window-clipboard.h
 * @date 2026/12/10
 * @author Hourier
 * @brief 選択範囲をクリップボードへ書く
 */

#include "main-win/main-win-wndproc-decision.h"

#define NOMINMAX
#include <windows.h>

//! メインウィンドウで選択した文字を、クリップボードへ渡す
class WindowClipboard {
public:
    static void copy_selection(HWND hwnd, const CellRange &selected);
};
