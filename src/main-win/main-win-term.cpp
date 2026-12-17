/*!
 * @file main-win-term.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief Windows版固有実装(ターミナル)
 */

#include "main-win/main-win-term.h"
#include "game-option/special-options.h"
#include "locale/multibyte-char.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-main.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-draw.h"
#include "main-win/main-win-term-layout.h"
#include "main-win/main-win-utils.h"
#include "term/gameterm.h"
#include "term/term-color-types.h"
#include "term/tile-layout.h"
#include "view/original-monster-catalog.h"
#include "view/original-symbol-tiles.h"
#include "view/original-tiles.h"
#include <cstdint>
#include <map>
#include <string_view>

#pragma comment(lib, "Msimg32.lib")

AngbandTermColors AngbandTermColors::instance;

/*!
 * @brief プロセスで唯一の描画色を返す
 * @return 色テーブルとカーソルのブラシ
 */
AngbandTermColors &AngbandTermColors::get_instance()
{
    return instance;
}

/*!
 * @brief 描画に使う色を返す
 * @param index 色番号
 * @return COLORREF
 */
COLORREF AngbandTermColors::color_at(int index) const
{
    return this->colors[static_cast<size_t>(index)];
}

/*!
 * @brief カーソルの黄色いブラシを返す
 * @return ブラシ。未作成なら nullptr
 */
HBRUSH AngbandTermColors::cursor_brush() const
{
    return this->yellow_brush;
}

/*!
 * @brief ゲームの色テーブルから、描画に使う色を作る
 */
void AngbandTermColors::refresh()
{
    for (size_t i = 0; i < this->colors.size(); i++) {
        const uint8_t rv = angband_color_table[i][1];
        const uint8_t gv = angband_color_table[i][2];
        const uint8_t bv = angband_color_table[i][3];
        this->colors[i] = RGB(rv, gv, bv);
    }
}

/*!
 * @brief カーソルの黄色いブラシを作る
 * @details 色を作ったあと、メインウィンドウの表示時に一度呼ぶ。
 */
void AngbandTermColors::create_cursor_brush()
{
    this->yellow_brush = CreateSolidBrush(this->color_at(TERM_YELLOW));
}

/*!
 * @brief カーソルのブラシを破棄する
 */
void AngbandTermColors::finalize()
{
    if (this->yellow_brush == nullptr) {
        return;
    }

    DeleteObject(this->yellow_brush);
    this->yellow_brush = nullptr;
}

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
 * @brief ターミナルのマス寸法を、画素計算に渡す値へ揃える
 * @param td 描画中のターミナル
 * @return タイルとフォントの寸法、クライアント領域の左上余白
 * @details 余白は uint32_t なので、画素計算の前に int へ変換する。
 */
static TermPixelMetrics pixel_metrics(const term_data &td)
{
    return { td.tile_wid, td.tile_hgt, static_cast<int>(td.size_ow1), static_cast<int>(td.size_oh1), td.font_wid, td.font_hgt };
}

/*!
 * @brief ターミナルの矩形を反転色で塗る
 */
void term_inversed_area(HWND hWnd, int x, int y, int w, int h)
{
    term_data *td = (term_data *)GetWindowLong(hWnd, 0);
    const auto area = inverted_area_rect(pixel_metrics(*td), x, y, w, h);
    const auto width = area.right - area.left;
    const auto height = area.bottom - area.top;

    HDC hdc = td->get_hdc();
    HBRUSH myBrush = CreateSolidBrush(RGB(255, 255, 255));
    HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, myBrush));
    HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(NULL_PEN)));

    PatBlt(hdc, area.left, area.top, width, height, PATINVERT);

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);

    RECT rect{ area.left, area.top, area.right, area.bottom };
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
    const auto area = cell_pixel_rect(pixel_metrics(*td), column, row, 1, 1);
    RECT rc{ area.left, area.top, area.right, area.bottom };

    HDC hdc = td->get_hdc();
    FrameRect(hdc, &rc, AngbandTermColors::get_instance().cursor_brush());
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
    const auto block = term_tile_block_at(*game_term->scr, column, row);
    const CursorBlock cursor{ column, row, block.x, block.y, block.width, block.height };
    const auto span = cursor.span();
    const auto area = cell_pixel_rect(pixel_metrics(*td), span.column, span.row, span.columns, span.rows);
    RECT rc{ area.left, area.top, area.right, area.bottom };

    HDC hdc = td->get_hdc();
    FrameRect(hdc, &rc, AngbandTermColors::get_instance().cursor_brush());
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
    const auto area = cell_pixel_rect(pixel_metrics(*td), column, row, cell_count, 1);
    RECT rc{ area.left, area.top, area.right, area.bottom };

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SelectObject(hdc, td->font_id);
    auto &wallpaper = AngbandWallpaper::get_instance();
    if (wallpaper.get_mode() != BackgroundMode::NONE) {
        wallpaper.draw(hdc, rc);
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
        WALL = LoadBitmapW(AngbandProcess::get_instance().handle(), APPLICATION_NAME.data());
        myBrush = CreatePatternBrush(WALL);
        init_done = true;
    }

    const auto metrics = pixel_metrics(*td);
    const auto block = cell_pixel_rect(metrics, column, row, cell_count, 1);
    RECT rc{ block.left, block.top, block.right, block.bottom };

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SetTextColor(hdc, AngbandTermColors::get_instance().color_at(color));

    SelectObject(hdc, td->font_id);
    auto &wallpaper = AngbandWallpaper::get_instance();
    if (wallpaper.get_mode() != BackgroundMode::NONE) {
        SetBkMode(hdc, TRANSPARENT);
    }

    ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
    if (wallpaper.get_mode() != BackgroundMode::NONE) {
        wallpaper.draw(hdc, rc);
    }

    // text は cell_count マスの文字を並べた文字列で、2 マスの文字は文字全体が 1 度だけ現れる。
    // 不透明の塗りは cell_count の幅。文字の配置と再描画矩形は文字の並びに従う。
    const auto placement = place_text_glyphs(metrics, column, row, text, use_bigtile);
    for (const auto &glyph : placement.glyphs) {
        RECT glyph_rect{ glyph.rect.left, glyph.rect.top, glyph.rect.right, glyph.rect.bottom };
        if (glyph.wall) {
            oldBrush = static_cast<HBRUSH>(SelectObject(hdc, myBrush));
            oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(NULL_PEN)));
            Rectangle(hdc, glyph_rect.left, glyph_rect.top, glyph_rect.right + 1, glyph_rect.bottom + 1);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
        } else if (glyph.wide) {
            to_wchar wc(glyph.text);
            const auto *buf = wc.wc_str();
            if (buf == NULL) {
                ExtTextOutA(hdc, glyph_rect.left, glyph_rect.top, ETO_CLIPPED, &glyph_rect, glyph.text.data(), static_cast<UINT>(glyph.text.length()), NULL);
            } else {
                ExtTextOutW(hdc, glyph_rect.left, glyph_rect.top, ETO_CLIPPED, &glyph_rect, buf, wcslen(buf), NULL);
            }
        } else {
            ExtTextOutA(hdc, glyph_rect.left, glyph_rect.top, ETO_CLIPPED, &glyph_rect, glyph.text.data(), 1, NULL);
        }
    }

    RECT refresh{ placement.refresh.left, placement.refresh.top, placement.refresh.right, placement.refresh.bottom };
    td->refresh(&refresh);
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
    HDC hdcMask = NULL;
    if (!use_graphics) {
        return term_wipe_win(column, row, cell_count);
    }

    const auto &tiles = Graphics::get_instance();
    const tile_info &infGraph = tiles.get_tile_info();
    const bool has_mask = (infGraph.hBitmapMask != NULL);
    int source_cell_width = infGraph.CellWidth;
    int source_cell_height = infGraph.CellHeight;
    int source_tile_width = infGraph.TileWidth;
    int source_tile_height = infGraph.TileHeight;
    const auto metrics = pixel_metrics(*td);
    int destination_cell_width = metrics.tile_width;
    int destination_cell_height = metrics.tile_height;
    int destination_width = destination_cell_width;
    if (use_bigtile) {
        destination_width *= 2;
    }

    const auto origin = cell_pixel_rect(metrics, column, row, 1, 1);
    int destination_x = origin.left + infGraph.OffsetX;
    int destination_y = origin.top + infGraph.OffsetY;
    HDC hdc = td->get_hdc();
    HDC hdcSrc = CreateCompatibleDC(hdc);
    HBITMAP hbmSrcOld = static_cast<HBITMAP>(SelectObject(hdcSrc, infGraph.hBitmap));

    if (has_mask) {
        hdcMask = CreateCompatibleDC(hdc);
        SelectObject(hdcMask, infGraph.hBitmapMask);
    }

    if (tiles.get_mode() == GraphicsMode::ORIGINAL_TERRAIN) {
        SetStretchBltMode(hdc, COLORONCOLOR);
        const auto base_height = destination_cell_height;
        static std::map<term_data *, OriginalTileFonts> font_cache;
        auto &fonts = font_cache[td];
        const auto font = fonts.get(original_tile_font_height(destination_cell_height, destination_width), false);
        const auto previous_font = SelectObject(hdc, font);
        const auto zoom_font = fonts.get(original_tile_zoom_font_height(base_height, destination_cell_width), true);
        const auto previous_bg_mode = SetBkMode(hdc, TRANSPARENT);
        for (auto i = 0; i < cell_count; ++i, destination_x += destination_cell_width) {
            // 一括描画には、左側のタイルで描画済みの右半分が含まれることがある。
            if (original_tiles::is_bigtile_continuation({ foreground_attributes[i], foreground_characters[i] })) {
                continue;
            }
            const auto block = term_tile_block_at(term_pict_buffer(), column + i, row);
            const auto extent = OriginalTerrainBlock{ destination_cell_width, base_height, block.width, block.height }.extent();
            destination_width = extent.width;
            destination_cell_height = extent.height;
            SelectObject(hdc, extent.zoomed_font ? zoom_font : font);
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
            const auto monster_tile = original_tiles::monster_catalog_available && original_tiles::decode_monster_catalog_tile({ foreground_attributes[i], foreground_characters[i] }).has_value();
            const auto foreground_differs = foreground_attributes[i] != background_attributes[i] || foreground_characters[i] != background_characters[i];
            const OriginalTerrainCell terrain_cell{ monster_tile, glyph_color.has_value(), foreground_differs };
            switch (terrain_cell.paint()) {
            case OriginalTerrainPaint::Monster:
                draw_tile(foreground_attributes[i], foreground_characters[i]);
                break;
            case OriginalTerrainPaint::Glyph: {
                const auto character = original_tile_glyph_character(foreground_characters[i]);
                SetTextColor(hdc, RGB(0, 0, 0));
                for (const auto &offset : { POINT{ -1, 0 }, POINT{ 1, 0 }, POINT{ 0, -1 }, POINT{ 0, 1 } }) {
                    auto shadow = cell;
                    OffsetRect(&shadow, offset.x, offset.y);
                    DrawTextA(hdc, &character, 1, &shadow, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }
                SetTextColor(hdc, AngbandTermColors::get_instance().color_at(*glyph_color));
                DrawTextA(hdc, &character, 1, &cell, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                break;
            }
            case OriginalTerrainPaint::Foreground:
                draw_tile(foreground_attributes[i], foreground_characters[i]);
                break;
            case OriginalTerrainPaint::Background:
                break;
            }
        }
        SetBkMode(hdc, previous_bg_mode);
        SelectObject(hdc, previous_font);
        SelectObject(hdcSrc, hbmSrcOld);
        DeleteDC(hdcSrc);
        td->refresh();
        return 0;
    }

    // 合わせた寸法は次のマスへ持ち越す。毎マス元の寸法へは戻さない。
    TermTileBlitPlan plan;
    plan.metrics = metrics;
    plan.source.cell_width = source_cell_width;
    plan.source.cell_height = source_cell_height;
    plan.source.tile_width = source_tile_width;
    plan.source.tile_height = source_tile_height;
    plan.source.offset_x = infGraph.OffsetX;
    plan.source.offset_y = infGraph.OffsetY;
    plan.source.has_mask = has_mask;
    plan.column = column;
    plan.row = row;
    plan.big_tile = use_bigtile;
    const auto blits = plan.blits(foreground_attributes, foreground_characters, background_attributes, background_characters);
    for (const auto &blit : blits) {
        switch (blit.op) {
        case TermTileBlit::Op::ExactMask:
            BitBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.background_source_x, blit.background_source_y, SRCCOPY);
            BitBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcMask, blit.foreground_source_x, blit.foreground_source_y, SRCAND);
            BitBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.foreground_source_x, blit.foreground_source_y, SRCPAINT);
            break;
        case TermTileBlit::Op::StretchMaskBackground:
            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcMask, blit.background_source_x, blit.background_source_y, blit.source_cell_width, blit.source_cell_height, SRCAND);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.background_source_x, blit.background_source_y, blit.source_cell_width, blit.source_cell_height, SRCPAINT);
            break;
        case TermTileBlit::Op::StretchMaskBoth:
            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcMask, blit.background_source_x, blit.background_source_y, blit.source_cell_width, blit.source_cell_height, SRCAND);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.background_source_x, blit.background_source_y, blit.source_cell_width, blit.source_cell_height, SRCPAINT);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcMask, blit.foreground_source_x, blit.foreground_source_y, blit.source_cell_width, blit.source_cell_height, SRCAND);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.foreground_source_x, blit.foreground_source_y, blit.source_cell_width, blit.source_cell_height, SRCPAINT);
            break;
        case TermTileBlit::Op::ExactCopy:
            BitBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.foreground_source_x, blit.foreground_source_y, SRCCOPY);
            break;
        case TermTileBlit::Op::StretchCopy:
            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchBlt(hdc, blit.dest_x, blit.dest_y, blit.dest_width, blit.dest_height, hdcSrc, blit.foreground_source_x, blit.foreground_source_y, blit.source_cell_width, blit.source_cell_height, SRCCOPY);
            break;
        }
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
