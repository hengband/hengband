/*!
 * @file main-win-term-window.cpp
 * @brief ターミナルウィンドウの大きさ、位置、フォント、再描画
 */

#include "main-win/main-win-term-window.h"
#include "term/gameterm.h"
#include <commdlg.h>

/*!
 * @brief (Windows版固有実装)Get the "size" for a window
 */
void term_getsize(term_data *td)
{
    if (td->cols < 1) {
        td->cols = 1;
    }
    if (td->rows < 1) {
        td->rows = 1;
    }

    TERM_LEN wid = td->cols * td->tile_wid + td->size_ow1 + td->size_ow2;
    TERM_LEN hgt = td->rows * td->tile_hgt + td->size_oh1 + td->size_oh2;

    RECT rw, rc;
    if (td->w) {
        GetWindowRect(td->w, &rw);
        GetClientRect(td->w, &rc);

        td->size_wid = (rw.right - rw.left) - (rc.right - rc.left) + wid;
        td->size_hgt = (rw.bottom - rw.top) - (rc.bottom - rc.top) + hgt;

        td->pos_x = rw.left;
        td->pos_y = rw.top;
    } else {
        /* Tempolary calculation */
        rc.left = 0;
        rc.right = wid;
        rc.top = 0;
        rc.bottom = hgt;
        AdjustWindowRectEx(&rc, td->dwStyle, TRUE, td->dwExStyle);
        td->size_wid = rc.right - rc.left;
        td->size_hgt = rc.bottom - rc.top;
    }
}

/*!
 * @brief Resize a window
 */
void term_window_resize(term_data *td)
{
    if (!td->w) {
        return;
    }

    SetWindowPos(td->w, 0, 0, 0, td->size_wid, td->size_hgt, SWP_NOMOVE | SWP_NOZORDER);
    if (!td->size_hack) {
        td->dispose_offscreen();
        term_activate(&td->t);
        term_redraw();
    }
}

/*!
 * @brief Force the use of a new font for a term_data.
 * This function may be called before the "window" is ready.
 * This function returns zero only if everything succeeds.
 * @note that the "font name" must be capitalized!!!
 */
errr term_force_font(term_data *td)
{
    if (td->font_id) {
        DeleteObject(td->font_id);
    }

    td->font_id = CreateFontIndirectW(&(td->lf));
    int wid = td->lf.lfWidth;
    int hgt = td->lf.lfHeight;
    if (!td->font_id) {
        return 1;
    }

    if (!wid || !hgt) {
        HDC hdcDesktop;
        HFONT hfOld;
        TEXTMETRIC tm;

        hdcDesktop = GetDC(HWND_DESKTOP);
        hfOld = static_cast<HFONT>(SelectObject(hdcDesktop, td->font_id));
        GetTextMetrics(hdcDesktop, &tm);
        SelectObject(hdcDesktop, hfOld);
        ReleaseDC(HWND_DESKTOP, hdcDesktop);

        wid = tm.tmAveCharWidth;
        hgt = tm.tmHeight;
    }

    td->font_wid = wid;
    td->font_hgt = hgt;

    return 0;
}

/*!
 * @brief Allow the user to change the font for this window.
 */
void term_change_font(term_data *td)
{
    CHOOSEFONTW cf{};
    cf.lStructSize = sizeof(cf);
    cf.Flags = CF_SCREENFONTS | CF_FIXEDPITCHONLY | CF_NOVERTFONTS | CF_INITTOLOGFONTSTRUCT;
    cf.lpLogFont = &(td->lf);

    if (!ChooseFontW(&cf)) {
        return;
    }

    term_force_font(td);
    td->tile_wid = td->font_wid;
    td->tile_hgt = td->font_hgt;
    term_getsize(td);
    term_window_resize(td);
}

/*!
 * @brief Allow the user to lock this window.
 */
void term_window_pos(term_data *td, HWND hWnd)
{
    SetWindowPos(td->w, hWnd, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
}

/*!
 * @brief Hack -- redraw a term_data
 */
void term_data_redraw(term_data *td)
{
    term_activate(&td->t);
    term_redraw();
    term_activate(term_screen);
}

/*!
 * @brief ターミナルのサイズ更新
 * @details 行数、列数の変更に対応する。
 * @param td term_dataのポインタ
 * @param resize_window trueの場合に再計算されたウインドウサイズにリサイズする
 */
void rebuild_term(term_data *td, bool resize_window)
{
    term_type *old = game_term;
    td->size_hack = true;
    term_activate(&td->t);
    term_getsize(td);
    if (resize_window) {
        term_window_resize(td);
    }
    td->dispose_offscreen();
    term_resize(td->cols, td->rows);
    td->size_hack = false;
    term_activate(old);
}
