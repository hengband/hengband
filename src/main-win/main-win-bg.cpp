/*!
 * @file main-win-bg.cpp
 * @date 2026/12/11
 * @author Hourier
 * @brief Windows版固有実装(壁紙)
 */

#include "main-win/main-win-bg.h"
#include "locale/language-switcher.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-state.h"
#include "term/z-util.h"
#include <algorithm>
#include <fmt/format.h>

HBITMAP hBG = NULL;

void finalize_bg()
{
    delete_bg();
}

void load_bg_prefs(void)
{
    // TODO 背景の設定読込
}

void delete_bg(void)
{
    if (hBG != NULL) {
        DeleteObject(hBG);
        hBG = NULL;
    }
}

bool load_bg(const std::filesystem::path &path)
{
    delete_bg();
    hBG = Graphics::read_graphic(path);

    return hBG != NULL;
}

void draw_bg(HDC hdc, RECT *r)
{
    if (!hBG) {
        return;
    }

    int x = r->left, y = r->top;
    int nx = x;
    int ny = y;
    BITMAP bm{};
    GetObject(hBG, sizeof(bm), &bm);
    int swid = bm.bmWidth;
    int shgt = bm.bmHeight;

    HDC hdcSrc = CreateCompatibleDC(hdc);
    HBITMAP hOld = static_cast<HBITMAP>(SelectObject(hdcSrc, hBG));

    do {
        int sx = nx % swid;
        int cwid = std::min<int>(swid - sx, r->right - nx);
        do {
            int sy = ny % shgt;
            int chgt = std::min<int>(shgt - sy, r->bottom - ny);
            BitBlt(hdc, nx, ny, cwid, chgt, hdcSrc, sx, sy, SRCCOPY);
            ny += chgt;
        } while (ny < r->bottom);

        ny = y;
        nx += cwid;
    } while (nx < r->right);

    SelectObject(hdcSrc, hOld);
    DeleteDC(hdcSrc);
}

/*!
 * @brief Initialize background
 */
static void init_background()
{
    // Flag set once "background" has been initialized
    static bool can_use_background = false;

    if (!can_use_background) {
        load_bg_prefs();
        can_use_background = true;
    }
}

/*!
 * @brief Change background mode
 * @param new_mode bg_mode
 * @param show_error trueに設定した場合のみ、エラーダイアログを表示する
 * @param force_redraw trueの場合、モード変更に関わらずウインドウを再描画する
 * @retval true success
 * @retval false failed
 */
bool change_bg_mode(bg_mode new_mode, bool show_error, bool force_redraw)
{
    bg_mode old_bg_mode = current_bg_mode;
    current_bg_mode = new_mode;
    if (current_bg_mode != bg_mode::BG_NONE) {
        init_background();
        if (!load_bg(wallpaper_path)) {
            current_bg_mode = bg_mode::BG_NONE;
            if (show_error) {
                const auto &wallaper_filename = wallpaper_path.string();
                plog(fmt::format(_("壁紙用ファイル '{}' を読み込めません。", "Can't load the image file '{}'."), wallaper_filename));
            }
        }
    } else {
        delete_bg();
    }

    const bool mode_changed = (current_bg_mode != old_bg_mode);
    if (mode_changed || force_redraw) {
        // 全ウインドウ再描画
        term_type *old = game_term;
        for (int i = 0; i < MAX_TERM_DATA; i++) {
            term_data *td = &data[i];
            if (td->visible) {
                term_activate(&td->t);
                term_redraw();
            }
        }
        term_activate(old);
    }

    return current_bg_mode == new_mode;
}
