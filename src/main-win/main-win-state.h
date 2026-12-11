#pragma once
/*!
 * @file main-win-state.h
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版で main-win.cpp とほかの翻訳単位が共有する状態
 */

#include "main-win/main-win-term.h"
#include "term/gameterm.h"
#include <filesystem>

extern term_data data[MAX_TERM_DATA]; //!< 各ターミナルの状態
extern POINT normsize; //!< 最大化する前のメインウィンドウの列数と行数
extern bool win_maximized; //!< 前回、メインウィンドウが最大化されていた
extern bool keep_subwindows; //!< フォーカスが無くてもサブウィンドウを表示する
extern std::filesystem::path path_ini_file; //!< ANGBAND.INI のフルパス
extern HINSTANCE hInstance; //!< アプリケーションのインスタンスハンドル
