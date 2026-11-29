/*!
 * @file main-win-state.cpp
 * @date 2026/11/29
 * @author Hourier
 * @brief Windows版で main-win.cpp と設定の読み書きが共有する状態
 */

#include "main-win/main-win-state.h"

term_data data[MAX_TERM_DATA];
POINT normsize;
bool win_maximized = false;
bg_mode current_bg_mode = bg_mode::BG_NONE;
std::filesystem::path wallpaper_path = "";
bool keep_subwindows = true;
std::filesystem::path path_ini_file;
