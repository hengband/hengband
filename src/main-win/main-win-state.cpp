/*!
 * @file main-win-state.cpp
 * @date 2026/12/11
 * @author Hourier
 * @brief Windows版で main-win.cpp とほかの翻訳単位が共有する状態
 */

#include "main-win/main-win-state.h"

term_data data[MAX_TERM_DATA];
POINT normsize;
bool win_maximized = false;
bool keep_subwindows = true;
std::filesystem::path path_ini_file;
HINSTANCE hInstance;
HBRUSH hbrYellow;
std::array<COLORREF, 256> win_clr{};
