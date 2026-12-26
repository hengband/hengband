#pragma once
/*!
 * @file main-win-wndproc.h
 * @brief Windows版のウィンドウ手続き
 */

#include "main-win/main-win-term.h"

//! ウィンドウ生成中に、手続きへ渡すターミナル
extern term_data *my_td;

int term_request_win_event(int v);
int term_request_win_flush();
LRESULT PASCAL main_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT PASCAL sub_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
