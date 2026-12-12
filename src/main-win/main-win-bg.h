#pragma once
/*!
 * @file main-win-bg.h
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows 版の壁紙
 */

#include "main-win/main-win-define.h"
#include <filesystem>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief 壁紙の表示方法
 * @details
 * ゲームは、下の `= 0` から `= 2` をユーザーの ini の `[Angband]` の `BackGround` に書く。次の起動では、その整数を読んで壁紙の表示方法を選ぶ。
 * 開発者がソースのこの整数を変えると、すでに ini を保存しているユーザーは、別の表示方法で起動する。
 */
enum class bg_mode {
    BG_NONE = 0,
    BG_ONE = 1,
    BG_PRESET = 2,
};

void load_bg_prefs();
void finalize_bg();

void delete_bg();
bool load_bg(const std::filesystem::path &path);
bool change_bg_mode(bg_mode new_mode, bool show_error = false, bool force_redraw = false);
void draw_bg(HDC hdc, RECT *r);
