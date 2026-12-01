#pragma once

#include "main-win/main-win-define.h"
#include <filesystem>
#define NOMINMAX
#include <windows.h>

/*!
 * mode of background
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
