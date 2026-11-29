/*!
 * @file main-win-term.cpp
 * @brief Windows版固有実装(ターミナル)
 */

#include "main-win/main-win-term.h"
#include "game-option/special-options.h"
#include "locale/multibyte-char.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-utils.h"
#include "term/tile-layout.h"
#include "view/original-monster-catalog.h"
#include "view/original-symbol-tiles.h"
#include "view/original-tiles.h"
#include <algorithm>
#include <map>
#include <string_view>

#pragma comment(lib, "Msimg32.lib")

/*!
 * @brief オフスクリーンのデバイスコンテキストを取得する
 * @param hWnd ウインドウハンドル
 * @return デバイスコンテキスト
 */
HDC double_buffering::get_hdc(HWND hWnd)
{
    if (!this->offscreen) {
        RECT rc;
        this->display = ::GetDC(hWnd);
        ::GetClientRect(hWnd, &rc);
        this->bitmap = ::CreateCompatibleBitmap(this->display, rc.right, rc.bottom);
        this->offscreen = ::CreateCompatibleDC(this->display);
        ::SelectObject(this->offscreen, this->bitmap);
    }
    return this->offscreen;
}

/*!
 * @brief オフスクリーン内容を表示画面に描画する
 * @param rect 描画範囲
 * @retval true 描画した
 * @retval false 描画なし。オフスクリーンが存在しない。
 */
bool double_buffering::render(const RECT &rect)
{
    if (this->offscreen) {
        ::BitBlt(this->display, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, this->offscreen, rect.left, rect.top, SRCCOPY);
        return true;
    } else {
        return false;
    }
}

/*!
 * @brief オフスクリーンを破棄する。
 * @details
 * リサイズ時にはオフスクリーンを破棄して
 * 呼び出し元で画面の再描画を行う必要がある。
 */
void double_buffering::dispose_offscreen()
{
    ::DeleteDC(this->offscreen);
    this->offscreen = NULL;
    ::DeleteObject(this->bitmap);
    this->bitmap = NULL;
    ::DeleteDC(this->display);
    this->display = NULL;
}

/*!
 * @brief termの反転色表示
 */
void term_inversed_area(HWND hWnd, int x, int y, int w, int h)
{
    term_data *td = (term_data *)GetWindowLong(hWnd, 0);
    int tx = td->size_ow1 + x * td->tile_wid;
    int ty = td->size_oh1 + y * td->tile_hgt;
    int tw = w * td->tile_wid - 1;
    int th = h * td->tile_hgt - 1;

    HDC hdc = td->get_hdc();
    HBRUSH myBrush = CreateSolidBrush(RGB(255, 255, 255));
    HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, myBrush));
    HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(NULL_PEN)));

    PatBlt(hdc, tx, ty, tw, th, PATINVERT);

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);

    RECT rect{ tx, ty, tx + tw, ty + th };
    td->refresh(&rect);
}

/*!
 * @brief Low level graphics (Assumes valid input).
 * @details
 * Draw a "cursor" at (x,y), using a "yellow box".
 */
errr term_curs_win(int x, int y)
{
    term_data *td = (term_data *)(game_term->data);
    int tile_wid, tile_hgt;
    tile_wid = td->tile_wid;
    tile_hgt = td->tile_hgt;

    RECT rc{};
    rc.left = x * tile_wid + td->size_ow1;
    rc.right = rc.left + tile_wid;
    rc.top = y * tile_hgt + td->size_oh1;
    rc.bottom = rc.top + tile_hgt;

    HDC hdc = td->get_hdc();
    FrameRect(hdc, &rc, hbrYellow);
    td->refresh(&rc);
    return 0;
}

/*!
 * @brief Low level graphics (Assumes valid input).
 * @details
 * Draw a "big cursor" at (x,y), using a "yellow box".
 */
errr term_bigcurs_win(int x, int y)
{
    term_data *td = (term_data *)(game_term->data);
    int tile_wid, tile_hgt;
    tile_wid = td->tile_wid;
    tile_hgt = td->tile_hgt;
    const auto block = term_tile_block_at(*game_term->scr, x, y);
    const auto columns = block.zoomed() ? 4 : 2;
    const auto rows = block.zoomed() ? 2 : 1;
    if (block.zoomed()) {
        x = block.x;
        y = block.y;
    }

    RECT rc{};
    rc.left = x * tile_wid + td->size_ow1;
    rc.right = rc.left + columns * tile_wid;
    rc.top = y * tile_hgt + td->size_oh1;
    rc.bottom = rc.top + rows * tile_hgt;

    HDC hdc = td->get_hdc();
    FrameRect(hdc, &rc, hbrYellow);
    td->refresh(&rc);
    return 0;
}

/*!
 * @brief Low level graphics (Assumes valid input).
 * @details
 * Erase a "block" of "n" characters starting at (x,y).
 */
errr term_wipe_win(int x, int y, int n)
{
    term_data *td = (term_data *)(game_term->data);
    RECT rc{};
    rc.left = x * td->tile_wid + td->size_ow1;
    rc.right = rc.left + n * td->tile_wid;
    rc.top = y * td->tile_hgt + td->size_oh1;
    rc.bottom = rc.top + td->tile_hgt;

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SelectObject(hdc, td->font_id);
    if (current_bg_mode != bg_mode::BG_NONE) {
        draw_bg(hdc, &rc);
    } else {
        ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
    }

    td->refresh(&rc);
    return 0;
}

/*!
 * @brief Low level graphics.  Assumes valid input.
 * @details
 * Draw several ("n") chars, with an attr, at a given location.
 *
 * All "graphic" data is handled by "term_pict_win()", below.
 *
 * One would think there is a more efficient method for telling a window
 * what color it should be using to draw with, but perhaps simply changing
 * it every time is not too inefficient.
 */
errr term_text_win(int x, int y, int n, TERM_COLOR a, concptr s)
{
    term_data *td = (term_data *)(game_term->data);
    static HBITMAP WALL;
    static HBRUSH myBrush, oldBrush;
    static HPEN oldPen;
    static bool init_done = false;

    if (!init_done) {
        WALL = LoadBitmapW(hInstance, AppName);
        myBrush = CreatePatternBrush(WALL);
        init_done = true;
    }

    RECT rc{ static_cast<LONG>(x * td->tile_wid + td->size_ow1), static_cast<LONG>(y * td->tile_hgt + td->size_oh1),
        static_cast<LONG>(rc.left + n * td->tile_wid), static_cast<LONG>(rc.top + td->tile_hgt) };
    RECT rc_start = rc;

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SetTextColor(hdc, win_clr[a]);

    SelectObject(hdc, td->font_id);
    if (current_bg_mode != bg_mode::BG_NONE) {
        SetBkMode(hdc, TRANSPARENT);
    }

    ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
    if (current_bg_mode != bg_mode::BG_NONE) {
        draw_bg(hdc, &rc);
    }

    rc.left += ((td->tile_wid - td->font_wid) / 2);
    rc.right = rc.left + td->font_wid;
    rc.top += ((td->tile_hgt - td->font_hgt) / 2);
    rc.bottom = rc.top + td->font_hgt;

    // s は n マスの文字を並べた文字列で、2 マスの文字 (多バイト文字) は文字全体が 1 度だけ現れる。
    // 英語版では s は n バイトだが、日本語版の UTF-8 の多バイト文字は 2〜4 バイトなので n バイト以上になる
#ifdef JP
    const std::string_view text(s);
#else
    const std::string_view text(s, n);
#endif
    for (size_t pos = 0; pos < text.length();) {
        // z-term が文字列を 2 マスの文字に分けるとき (term_queue_chars()) と同じく、先頭バイトで文字の長さを決める (英語版では常に 1)
        const auto ch = text.substr(pos, mb_char_length_at(text, pos));
        pos += ch.length();
        const auto is_wide = ch.length() > 1;
        if (is_wide) {
            rc.right += td->font_wid;
        }

        if ((use_bigtile && (ch == "■")) || (ch.front() == 127)) {
            oldBrush = static_cast<HBRUSH>(SelectObject(hdc, myBrush));
            oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(NULL_PEN)));
            Rectangle(hdc, rc.left, rc.top, rc.right + 1, rc.bottom + 1);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
        } else if (is_wide) {
            to_wchar wc(ch);
            const auto *buf = wc.wc_str();
            if (buf == NULL) {
                ExtTextOutA(hdc, rc.left, rc.top, ETO_CLIPPED, &rc, ch.data(), static_cast<UINT>(ch.length()), NULL);
            } else {
                ExtTextOutW(hdc, rc.left, rc.top, ETO_CLIPPED, &rc, buf, wcslen(buf), NULL);
            }
        } else {
            ExtTextOutA(hdc, rc.left, rc.top, ETO_CLIPPED, &rc, ch.data(), 1, NULL);
        }

        if (is_wide) {
            rc.right -= td->font_wid;
        }

        const auto cells = is_wide ? 2 : 1;
        rc.left += cells * td->tile_wid;
        rc.right += cells * td->tile_wid;
    }

    rc.left = rc_start.left;
    rc.top = rc_start.top;
    td->refresh(&rc);
    return 0;
}

// Original32の字形フォントは、端末とセル寸法から求めた高さごとに再利用する。
class OriginalTileFonts {
public:
    OriginalTileFonts() = default;
    OriginalTileFonts(const OriginalTileFonts &) = delete;
    OriginalTileFonts(OriginalTileFonts &&) = delete;
    OriginalTileFonts &operator=(const OriginalTileFonts &) = delete;
    OriginalTileFonts &operator=(OriginalTileFonts &&) = delete;
    ~OriginalTileFonts()
    {
        for (auto &font : fonts) {
            if (font.handle) {
                DeleteObject(font.handle);
            }
        }
    }

    HFONT get(int height, bool zoomed)
    {
        auto &font = fonts[zoomed ? 1 : 0];
        if (!font.handle || font.height != height) {
            const auto replacement = CreateFontW(-height, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, FIXED_PITCH, L"Consolas");
            if (replacement) {
                if (font.handle) {
                    DeleteObject(font.handle);
                }
                font.handle = replacement;
                font.height = height;
            }
        }
        return font.handle;
    }

private:
    struct CachedFont {
        HFONT handle = nullptr;
        int height = 0;
    };
    CachedFont fonts[2];
};

/*!
 * @brief Low level graphics.  Assumes valid input.
 * @details
 * Draw an array of "special" attr/char pairs at the given location.
 *
 * We use the "term_pict_win()" function for "graphic" data, which are
 * encoded by setting the "high-bits" of both the "attr" and the "char"
 * data.  We use the "attr" to represent the "row" of the main bitmap,
 * and the "char" to represent the "col" of the main bitmap.  The use
 * of this function is induced by the "higher_pict" flag.
 *
 * If "graphics" is not available, we simply "wipe" the given grids.
 */
errr term_pict_win(TERM_LEN x, TERM_LEN y, int n, const TERM_COLOR *ap, concptr cp, const TERM_COLOR *tap, concptr tcp)
{
    term_data *td = (term_data *)(game_term->data);
    int i;
    HDC hdcMask = NULL;
    if (!use_graphics) {
        return term_wipe_win(x, y, n);
    }

    const tile_info &infGraph = graphic.get_tile_info();
    const bool has_mask = (infGraph.hBitmapMask != NULL);
    TERM_LEN w1 = infGraph.CellWidth;
    TERM_LEN h1 = infGraph.CellHeight;
    TERM_LEN tw1 = infGraph.TileWidth;
    TERM_LEN th1 = infGraph.TileHeight;
    TERM_LEN w2, h2, tw2 = 0;
    w2 = td->tile_wid;
    h2 = td->tile_hgt;
    tw2 = w2;
    if (use_bigtile) {
        tw2 *= 2;
    }

    TERM_LEN x2 = x * w2 + td->size_ow1 + infGraph.OffsetX;
    TERM_LEN y2 = y * h2 + td->size_oh1 + infGraph.OffsetY;
    HDC hdc = td->get_hdc();
    HDC hdcSrc = CreateCompatibleDC(hdc);
    HBITMAP hbmSrcOld = static_cast<HBITMAP>(SelectObject(hdcSrc, infGraph.hBitmap));

    if (has_mask) {
        hdcMask = CreateCompatibleDC(hdc);
        SelectObject(hdcMask, infGraph.hBitmapMask);
    }

    if (graphic.get_mode() == graphics_mode::GRAPHICS_ORIGINAL_TERRAIN) {
        SetStretchBltMode(hdc, COLORONCOLOR);
        const auto base_height = h2;
        static std::map<term_data *, OriginalTileFonts> font_cache;
        auto &fonts = font_cache[td];
        const auto font = fonts.get(std::max(8, std::min<int>(h2 - 4, tw2)), false);
        const auto previous_font = SelectObject(hdc, font);
        const auto zoom_font = fonts.get(std::max(8, std::min<int>(base_height * 2 - 4, w2 * 4)), true);
        const auto previous_bg_mode = SetBkMode(hdc, TRANSPARENT);
        for (i = 0; i < n; ++i, x2 += w2) {
            // 一括描画には、左側のタイルで描画済みの右半分が含まれることがある。
            if (original_tiles::is_bigtile_continuation({ ap[i], cp[i] })) {
                continue;
            }
            const auto block = term_tile_block_at(term_pict_buffer(), x + i, y);
            tw2 = w2 * block.width;
            h2 = base_height * block.height;
            SelectObject(hdc, block.zoomed() ? zoom_font : font);
            RECT cell = { x2, y2, x2 + tw2, y2 + h2 };
            FillRect(hdc, &cell, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            const auto draw_tile = [&](TERM_COLOR color, char character) {
                const auto source = original_tiles::tile_source({ color, character });
                if (!source) {
                    return;
                }
                const auto source_x = source->column * w1;
                const auto source_y = source->row * h1;
                if (source->transparent) {
                    TransparentBlt(hdc, x2, y2, tw2, h2, hdcSrc, source_x, source_y, w1, h1, RGB(255, 0, 255));
                } else {
                    StretchBlt(hdc, x2, y2, tw2, h2, hdcSrc, source_x, source_y, w1, h1, SRCCOPY);
                }
            };
            draw_tile(tap[i], tcp[i]);
            const auto glyph_color = original_tiles::decode_glyph_color({ ap[i], cp[i] });
            if (original_tiles::monster_catalog_available && original_tiles::decode_monster_catalog_tile({ ap[i], cp[i] })) {
                draw_tile(ap[i], cp[i]);
            } else if (glyph_color) {
                char character = cp[i] & 0x7f;
                SetTextColor(hdc, RGB(0, 0, 0));
                for (const auto &offset : { POINT{ -1, 0 }, POINT{ 1, 0 }, POINT{ 0, -1 }, POINT{ 0, 1 } }) {
                    auto shadow = cell;
                    OffsetRect(&shadow, offset.x, offset.y);
                    DrawTextA(hdc, &character, 1, &shadow, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }
                SetTextColor(hdc, win_clr[*glyph_color]);
                DrawTextA(hdc, &character, 1, &cell, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            } else if (ap[i] != tap[i] || cp[i] != tcp[i]) {
                draw_tile(ap[i], cp[i]);
            }
        }
        SetBkMode(hdc, previous_bg_mode);
        SelectObject(hdc, previous_font);
        SelectObject(hdcSrc, hbmSrcOld);
        DeleteDC(hdcSrc);
        td->refresh();
        return 0;
    }

    for (i = 0; i < n; i++, x2 += w2) {
        TERM_COLOR a = ap[i];
        char c = cp[i];
        int row = (a & 0x7F);
        int col = (c & 0x7F);
        TERM_LEN x1 = col * w1;
        TERM_LEN y1 = row * h1;

        if (has_mask) {
            TERM_LEN x3 = (tcp[i] & 0x7F) * w1;
            TERM_LEN y3 = (tap[i] & 0x7F) * h1;
            tw2 = tw2 * w1 / tw1;
            h2 = h2 * h1 / th1;
            if ((tw1 == tw2) && (th1 == h2)) {
                BitBlt(hdc, x2, y2, tw2, h2, hdcSrc, x3, y3, SRCCOPY);
                BitBlt(hdc, x2, y2, tw2, h2, hdcMask, x1, y1, SRCAND);
                BitBlt(hdc, x2, y2, tw2, h2, hdcSrc, x1, y1, SRCPAINT);
                continue;
            }

            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchBlt(hdc, x2, y2, tw2, h2, hdcMask, x3, y3, w1, h1, SRCAND);
            StretchBlt(hdc, x2, y2, tw2, h2, hdcSrc, x3, y3, w1, h1, SRCPAINT);
            if ((x1 != x3) || (y1 != y3)) {
                StretchBlt(hdc, x2, y2, tw2, h2, hdcMask, x1, y1, w1, h1, SRCAND);
                StretchBlt(hdc, x2, y2, tw2, h2, hdcSrc, x1, y1, w1, h1, SRCPAINT);
            }

            continue;
        }

        if ((w1 == tw2) && (h1 == h2)) {
            BitBlt(hdc, x2, y2, tw2, h2, hdcSrc, x1, y1, SRCCOPY);
            continue;
        }

        SetStretchBltMode(hdc, COLORONCOLOR);
        StretchBlt(hdc, x2, y2, tw2, h2, hdcSrc, x1, y1, w1, h1, SRCCOPY);
    }

    SelectObject(hdcSrc, hbmSrcOld);
    DeleteDC(hdcSrc);
    if (has_mask) {
        SelectObject(hdcMask, hbmSrcOld);
        DeleteDC(hdcMask);
    }

    td->refresh();
    return 0;
}
