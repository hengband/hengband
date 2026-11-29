#pragma once
/*!
 * @file main-win-term-window.h
 * @brief ターミナルウィンドウの大きさ、位置、フォント、再描画
 */

#include "main-win/main-win-term.h"

void term_getsize(term_data *td);
void term_window_resize(term_data *td);
errr term_force_font(term_data *td);
void term_change_font(term_data *td);
void term_window_pos(term_data *td, HWND hWnd);
void term_data_redraw(term_data *td);
void rebuild_term(term_data *td, bool resize_window = true);
