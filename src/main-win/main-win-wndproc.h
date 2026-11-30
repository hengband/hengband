#pragma once
/*!
 * @file main-win-wndproc.h
 * @brief Windows版のウィンドウ手続き
 * @details クリップボードの処理は、メインウィンドウの手続きの中に置く。
 */

#include "main-win/main-win-term.h"

//! ウィンドウ生成中に、手続きへ渡すターミナル
extern term_data *my_td;

//! マクロトリガーにするキー
extern bool special_key[256];

//! 修飾キーがあってもマクロにしないキー
extern bool ignore_key[256];

int term_xtra_win_event(int v);
int term_xtra_win_flush();
LRESULT PASCAL main_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT PASCAL sub_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
