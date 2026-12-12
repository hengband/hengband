/*!
 * @file main-win-bg.cpp
 * @date 2026/12/12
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

AngbandWallpaper AngbandWallpaper::instance;

/*!
 * @brief プロセスで唯一の壁紙管理を返す
 * @return 壁紙の表示方法と画像
 */
AngbandWallpaper &AngbandWallpaper::get_instance()
{
    return instance;
}

/*!
 * @brief 壁紙の表示方法を返す
 * @return いまの表示方法
 */
BackgroundMode AngbandWallpaper::get_mode() const
{
    return this->mode;
}

/*!
 * @brief 壁紙の表示方法を覚える
 * @param new_mode 新しい表示方法
 * @details 画像は読み直さない。表示の切り替えは change_mode() が行う。
 */
void AngbandWallpaper::set_mode(BackgroundMode new_mode)
{
    this->mode = new_mode;
}

/*!
 * @brief 壁紙ファイルを返す
 * @return いまの壁紙ファイル
 */
const std::filesystem::path &AngbandWallpaper::get_path() const
{
    return this->path;
}

/*!
 * @brief 壁紙ファイルを覚える
 * @param file 壁紙ファイル
 * @details 画像は読み直さない。表示の切り替えは change_mode() が行う。
 */
void AngbandWallpaper::set_path(const std::filesystem::path &file)
{
    this->path = file;
}

/*!
 * @brief 表示中の壁紙を破棄する
 */
void AngbandWallpaper::delete_bitmap()
{
    if (this->bitmap == nullptr) {
        return;
    }

    DeleteObject(this->bitmap);
    this->bitmap = nullptr;
}

/*!
 * @brief 壁紙ファイルを読み、表示中の画像と差し替える
 * @param file 壁紙ファイル
 * @return 読めたら true
 */
bool AngbandWallpaper::load_bitmap(const std::filesystem::path &file)
{
    this->delete_bitmap();
    this->bitmap = Graphics::read_graphic(file);
    return this->bitmap != nullptr;
}

/*!
 * @brief 壁紙の画像を破棄する
 */
void AngbandWallpaper::finalize()
{
    this->delete_bitmap();
}

/*!
 * @brief 壁紙の表示方法を切り替える
 * @param new_mode 新しい表示方法
 * @param show_error true のときだけ、読めなかった旨を出す
 * @param force_redraw true のとき、表示方法が同じでもウィンドウを描き直す
 * @return 指定した表示方法になったら true
 */
bool AngbandWallpaper::change_mode(BackgroundMode new_mode, bool show_error, bool force_redraw)
{
    const auto old_mode = this->mode;
    this->mode = new_mode;
    if (this->mode != BackgroundMode::NONE) {
        if (!this->load_bitmap(this->path)) {
            this->mode = BackgroundMode::NONE;
            if (show_error) {
                const auto &wallaper_filename = this->path.string();
                plog(fmt::format(_("壁紙用ファイル '{}' を読み込めません。", "Can't load the image file '{}'."), wallaper_filename));
            }
        }
    } else {
        this->delete_bitmap();
    }

    const auto mode_changed = this->mode != old_mode;
    if (mode_changed || force_redraw) {
        // 全ウィンドウ再描画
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

    return this->mode == new_mode;
}

/*!
 * @brief 矩形へ壁紙を敷き詰める
 * @param hdc 描画先
 * @param rect 敷き詰める範囲
 */
void AngbandWallpaper::draw(HDC hdc, const RECT &rect)
{
    if (this->bitmap == nullptr) {
        return;
    }

    int x = rect.left, y = rect.top;
    int nx = x;
    int ny = y;
    BITMAP bm{};
    GetObject(this->bitmap, sizeof(bm), &bm);
    int swid = bm.bmWidth;
    int shgt = bm.bmHeight;

    HDC hdcSrc = CreateCompatibleDC(hdc);
    HBITMAP hOld = static_cast<HBITMAP>(SelectObject(hdcSrc, this->bitmap));

    do {
        int sx = nx % swid;
        int cwid = std::min<int>(swid - sx, rect.right - nx);
        do {
            int sy = ny % shgt;
            int chgt = std::min<int>(shgt - sy, rect.bottom - ny);
            BitBlt(hdc, nx, ny, cwid, chgt, hdcSrc, sx, sy, SRCCOPY);
            ny += chgt;
        } while (ny < rect.bottom);

        ny = y;
        nx += cwid;
    } while (nx < rect.right);

    SelectObject(hdcSrc, hOld);
    DeleteDC(hdcSrc);
}
