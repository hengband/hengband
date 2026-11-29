#pragma once
/*!
 * @file main-win-state.h
 * @date 2026/11/29
 * @author Hourier
 * @brief Windows版で main-win.cpp とほかの翻訳単位が共有する状態
 */

#include "main-win/main-win-bg.h"
#include "main-win/main-win-term.h"
#include "term/gameterm.h"
#include <filesystem>

extern term_data data[MAX_TERM_DATA]; //!< 各ターミナルの状態
extern POINT normsize; //!< 最大化する前のメインウィンドウの列数と行数
extern bool win_maximized; //!< 前回、メインウィンドウが最大化されていた
extern bg_mode current_bg_mode; //!< 壁紙の表示方法
extern std::filesystem::path wallpaper_path; //!< 壁紙ファイル
extern bool keep_subwindows; //!< フォーカスが無くてもサブウィンドウを表示する
extern std::filesystem::path path_ini_file; //!< ANGBAND.INI のフルパス
extern HINSTANCE hInstance; //!< アプリケーションのインスタンスハンドル
extern HBRUSH hbrYellow; //!< カーソル用の黄色いブラシ
extern LPCWSTR AppName; //!< アプリケーション名。ウィンドウクラス名にも使う
extern COLORREF win_clr[256]; //!< パレットから作った色
extern bool game_in_progress; //!< ゲームの開始後
extern bool movie_in_progress; //!< ムービーの再生中
extern bool initialized; //!< メニューの「新規」「開く」が使える
