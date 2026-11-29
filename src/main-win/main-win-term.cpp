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
#include <cstdint>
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
int term_curs_win(int column, int row)
{
    term_data *td = (term_data *)(game_term->data);
    int tile_wid, tile_hgt;
    tile_wid = td->tile_wid;
    tile_hgt = td->tile_hgt;

    RECT rc{};
    rc.left = column * tile_wid + td->size_ow1;
    rc.right = rc.left + tile_wid;
    rc.top = row * tile_hgt + td->size_oh1;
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
int term_bigcurs_win(int column, int row)
{
    term_data *td = (term_data *)(game_term->data);
    int tile_wid, tile_hgt;
    tile_wid = td->tile_wid;
    tile_hgt = td->tile_hgt;
    const auto block = term_tile_block_at(*game_term->scr, column, row);
    const auto columns = block.zoomed() ? 4 : 2;
    const auto rows = block.zoomed() ? 2 : 1;
    if (block.zoomed()) {
        column = block.x;
        row = block.y;
    }

    RECT rc{};
    rc.left = column * tile_wid + td->size_ow1;
    rc.right = rc.left + columns * tile_wid;
    rc.top = row * tile_hgt + td->size_oh1;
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
int term_wipe_win(int column, int row, int cell_count)
{
    term_data *td = (term_data *)(game_term->data);
    RECT rc{};
    rc.left = column * td->tile_wid + td->size_ow1;
    rc.right = rc.left + cell_count * td->tile_wid;
    rc.top = row * td->tile_hgt + td->size_oh1;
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
int term_text_win(int column, int row, int cell_count, uint8_t color, std::string_view text)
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

    RECT rc{ static_cast<LONG>(column * td->tile_wid + td->size_ow1), static_cast<LONG>(row * td->tile_hgt + td->size_oh1),
        static_cast<LONG>(rc.left + cell_count * td->tile_wid), static_cast<LONG>(rc.top + td->tile_hgt) };
    RECT rc_start = rc;

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SetTextColor(hdc, win_clr[color]);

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

    // text は cell_count マスの文字を並べた文字列で、2 マスの文字 (多バイト文字) は文字全体が 1 度だけ現れる。
    // 英語版では text は cell_count バイトだが、日本語版の UTF-8 の多バイト文字は 2〜4 バイトなので cell_count バイト以上になる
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
int term_pict_win(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters)
{
    const auto cell_count = static_cast<int>(foreground_attributes.size());
    term_data *td = (term_data *)(game_term->data);
    int i;
    HDC hdcMask = NULL;
    if (!use_graphics) {
        return term_wipe_win(column, row, cell_count);
    }

    const tile_info &infGraph = graphic.get_tile_info();
    const bool has_mask = (infGraph.hBitmapMask != NULL);
    int source_cell_width = infGraph.CellWidth;
    int source_cell_height = infGraph.CellHeight;
    int source_tile_width = infGraph.TileWidth;
    int source_tile_height = infGraph.TileHeight;
    int destination_cell_width, destination_cell_height, destination_width = 0;
    destination_cell_width = td->tile_wid;
    destination_cell_height = td->tile_hgt;
    destination_width = destination_cell_width;
    if (use_bigtile) {
        destination_width *= 2;
    }

    int destination_x = column * destination_cell_width + td->size_ow1 + infGraph.OffsetX;
    int destination_y = row * destination_cell_height + td->size_oh1 + infGraph.OffsetY;
    HDC hdc = td->get_hdc();
    HDC hdcSrc = CreateCompatibleDC(hdc);
    HBITMAP hbmSrcOld = static_cast<HBITMAP>(SelectObject(hdcSrc, infGraph.hBitmap));

    if (has_mask) {
        hdcMask = CreateCompatibleDC(hdc);
        SelectObject(hdcMask, infGraph.hBitmapMask);
    }

    if (graphic.get_mode() == graphics_mode::GRAPHICS_ORIGINAL_TERRAIN) {
        SetStretchBltMode(hdc, COLORONCOLOR);
        const auto base_height = destination_cell_height;
        static std::map<term_data *, OriginalTileFonts> font_cache;
        auto &fonts = font_cache[td];
        const auto font = fonts.get(std::max(8, std::min<int>(destination_cell_height - 4, destination_width)), false);
        const auto previous_font = SelectObject(hdc, font);
        const auto zoom_font = fonts.get(std::max(8, std::min<int>(base_height * 2 - 4, destination_cell_width * 4)), true);
        const auto previous_bg_mode = SetBkMode(hdc, TRANSPARENT);
        for (i = 0; i < cell_count; ++i, destination_x += destination_cell_width) {
            // 一括描画には、左側のタイルで描画済みの右半分が含まれることがある。
            if (original_tiles::is_bigtile_continuation({ foreground_attributes[i], foreground_characters[i] })) {
                continue;
            }
            const auto block = term_tile_block_at(term_pict_buffer(), column + i, row);
            destination_width = destination_cell_width * block.width;
            destination_cell_height = base_height * block.height;
            SelectObject(hdc, block.zoomed() ? zoom_font : font);
            RECT cell = { destination_x, destination_y, destination_x + destination_width, destination_y + destination_cell_height };
            FillRect(hdc, &cell, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            const auto draw_tile = [&](uint8_t color, char character) {
                const auto source = original_tiles::tile_source({ color, character });
                if (!source) {
                    return;
                }
                const auto source_x = source->column * source_cell_width;
                const auto source_y = source->row * source_cell_height;
                if (source->transparent) {
                    TransparentBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, source_x, source_y, source_cell_width, source_cell_height, RGB(255, 0, 255));
                } else {
                    StretchBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, source_x, source_y, source_cell_width, source_cell_height, SRCCOPY);
                }
            };
            draw_tile(background_attributes[i], background_characters[i]);
            const auto glyph_color = original_tiles::decode_glyph_color({ foreground_attributes[i], foreground_characters[i] });
            if (original_tiles::monster_catalog_available && original_tiles::decode_monster_catalog_tile({ foreground_attributes[i], foreground_characters[i] })) {
                draw_tile(foreground_attributes[i], foreground_characters[i]);
            } else if (glyph_color) {
                char character = foreground_characters[i] & 0x7f;
                SetTextColor(hdc, RGB(0, 0, 0));
                for (const auto &offset : { POINT{ -1, 0 }, POINT{ 1, 0 }, POINT{ 0, -1 }, POINT{ 0, 1 } }) {
                    auto shadow = cell;
                    OffsetRect(&shadow, offset.x, offset.y);
                    DrawTextA(hdc, &character, 1, &shadow, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }
                SetTextColor(hdc, win_clr[*glyph_color]);
                DrawTextA(hdc, &character, 1, &cell, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            } else if (foreground_attributes[i] != background_attributes[i] || foreground_characters[i] != background_characters[i]) {
                draw_tile(foreground_attributes[i], foreground_characters[i]);
            }
        }
        SetBkMode(hdc, previous_bg_mode);
        SelectObject(hdc, previous_font);
        SelectObject(hdcSrc, hbmSrcOld);
        DeleteDC(hdcSrc);
        td->refresh();
        return 0;
    }

    for (i = 0; i < cell_count; i++, destination_x += destination_cell_width) {
        uint8_t attribute = foreground_attributes[i];
        char tile_character = foreground_characters[i];
        int bitmap_row = (attribute & 0x7F);
        int bitmap_column = (tile_character & 0x7F);
        int foreground_source_x = bitmap_column * source_cell_width;
        int foreground_source_y = bitmap_row * source_cell_height;

        if (has_mask) {
            int background_source_x = (background_characters[i] & 0x7F) * source_cell_width;
            int background_source_y = (background_attributes[i] & 0x7F) * source_cell_height;
            destination_width = destination_width * source_cell_width / source_tile_width;
            destination_cell_height = destination_cell_height * source_cell_height / source_tile_height;
            if ((source_tile_width == destination_width) && (source_tile_height == destination_cell_height)) {
                BitBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, background_source_x, background_source_y, SRCCOPY);
                BitBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcMask, foreground_source_x, foreground_source_y, SRCAND);
                BitBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, foreground_source_x, foreground_source_y, SRCPAINT);
                continue;
            }

            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcMask, background_source_x, background_source_y, source_cell_width, source_cell_height, SRCAND);
            StretchBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, background_source_x, background_source_y, source_cell_width, source_cell_height, SRCPAINT);
            if ((foreground_source_x != background_source_x) || (foreground_source_y != background_source_y)) {
                StretchBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcMask, foreground_source_x, foreground_source_y, source_cell_width, source_cell_height, SRCAND);
                StretchBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, foreground_source_x, foreground_source_y, source_cell_width, source_cell_height, SRCPAINT);
            }

            continue;
        }

        if ((source_cell_width == destination_width) && (source_cell_height == destination_cell_height)) {
            BitBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, foreground_source_x, foreground_source_y, SRCCOPY);
            continue;
        }

        SetStretchBltMode(hdc, COLORONCOLOR);
        StretchBlt(hdc, destination_x, destination_y, destination_width, destination_cell_height, hdcSrc, foreground_source_x, foreground_source_y, source_cell_width, source_cell_height, SRCCOPY);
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
