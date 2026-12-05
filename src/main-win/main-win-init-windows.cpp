/*!
 * @file main-win-init-windows.cpp
 * @brief 設定を読み、ターミナルのウィンドウを作る
 */

#include "main-win/main-win-init-windows.h"
#include "locale/language-switcher.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-window-defaults.h"
#include "main-win/main-win-wndclass.h"
#include "main-win/main-win-wndproc.h"
#include "term/term-color-types.h"
#include "term/z-util.h"

/*!
 * @brief Create the windows
 * @details
 * First, instantiate the "default" values, then read the "ini_file"
 * to over-ride selected values, then create the windows, and fonts.
 *
 * Must use SW_SHOW not SW_SHOWNA, since on 256 color display
 * must make active to realize the palette.
 */
void init_windows()
{
    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        auto *td = &data[i];
        *td = {};
        const WindowDefaults defaults(i);
        const auto geometry = defaults.geometry();
        td->name = geometry.name.data();
        td->rows = geometry.rows;
        td->cols = geometry.cols;
        td->visible = geometry.visible;
        td->size_ow1 = geometry.margin;
        td->size_ow2 = geometry.margin;
        td->size_oh1 = geometry.margin;
        td->size_oh2 = geometry.margin;
        td->pos_x = geometry.pos_x;
        td->pos_y = geometry.pos_y;
        td->posfix = geometry.position_fixed;
    }

    load_prefs();

    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        auto *td = &data[i];
        const WindowDefaults defaults(i);
        const auto style = defaults.style();
        td->dwStyle = style.style;
        td->dwExStyle = style.extended_style;
        if (style.force_visible) {
            td->visible = true;
        }
    }

    /* Font of each window */
    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        auto *td = &data[i];
        wcsncpy(td->lf.lfFaceName, to_wchar(td->font_want).wc_str(), LF_FACESIZE);
        td->lf.lfCharSet = _(SHIFTJIS_CHARSET, DEFAULT_CHARSET);
        td->lf.lfPitchAndFamily = FIXED_PITCH | FF_DONTCARE;
        term_force_font(td);
        if (!td->tile_wid) {
            td->tile_wid = td->font_wid;
        }
        if (!td->tile_hgt) {
            td->tile_hgt = td->font_hgt;
        }
        term_getsize(td);
        term_window_resize(td);
    }

    /* Create sub windows */
    for (auto i = MAX_TERM_DATA - 1; i >= 1; --i) {
        auto *td = &data[i];

        my_td = td;
        td->w = CreateWindowExW(
            td->dwExStyle, ANGBAND_WINDOW_CLASS.data(), td->name, td->dwStyle, td->pos_x, td->pos_y, td->size_wid, td->size_hgt, HWND_DESKTOP, NULL, hInstance, NULL);
        my_td = NULL;

        if (td->w == NULL) {
            quit(_("サブウィンドウに作成に失敗しました", "Failed to create sub-window"));
            return; // 静的解析対応.
        }

        td->size_hack = true;
        term_getsize(td);
        term_window_resize(td);

        if (td->visible) {
            ShowWindow(td->w, SW_SHOW);
        }
        td->size_hack = false;

        term_data_link(td);
        angband_terms[i] = &td->t;

        if (td->visible) {
            /* Activate the window */
            SetActiveWindow(td->w);
        }

        if (td->posfix) {
            term_window_pos(td, HWND_TOPMOST);
        } else {
            term_window_pos(td, td->w);
        }
    }

    /* Create main window */
    auto *td = &data[0];
    my_td = td;
    td->w = CreateWindowExW(
        td->dwExStyle, AppName, _(L"変愚蛮怒", td->name), td->dwStyle,
        td->pos_x, td->pos_y, td->size_wid, td->size_hgt, HWND_DESKTOP, NULL, hInstance, NULL);
    my_td = NULL;

    if (td->w == NULL) {
        quit(_("メインウィンドウの作成に失敗しました", "Failed to create main window"));
        return; // 静的解析対応.
    }

    /* Resize */
    td->size_hack = true;
    term_getsize(td);
    term_window_resize(td);
    td->size_hack = false;

    term_data_link(td);
    angband_terms[0] = &td->t;
    normsize.x = td->cols;
    normsize.y = td->rows;

    if (win_maximized) {
        ShowWindow(td->w, SW_SHOWMAXIMIZED);
    } else {
        ShowWindow(td->w, SW_SHOW);
    }

    SetWindowPos(td->w, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    hbrYellow = CreateSolidBrush(win_clr[TERM_YELLOW]);
    (void)term_xtra_win_flush();
}
