#pragma once
/*!
 * @file main-win-wndproc.h
 * @date 2026/12/10
 * @author Hourier
 * @brief Windows版のウィンドウ手続き
 * @details 手続きの宣言と、初期化が埋めるキー表を置く。
 */

#include "main-win/main-win-term.h"

#include <array>
#include <cstdint>

//! ウィンドウ生成中に、手続きへ渡すターミナル
extern term_data *my_td;

//! 特殊キーにする仮想キー
extern const std::array<uint8_t, 77> special_key_list;

//! 修飾キーがあってもマクロにしないキー。メニュー文字を含む
extern const std::array<uint8_t, 17> ignore_key_list;

//! マクロトリガーにするキー
extern bool special_key[256];

//! 修飾キーがあってもマクロにしないキー
extern bool ignore_key[256];

int term_xtra_win_event(int v);
int term_xtra_win_flush();
LRESULT PASCAL main_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT PASCAL sub_window_procedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
