#pragma once
/*!
 * @file main-win-term-layout.h
 * @brief ターミナル描画の画素配置
 * @details
 * ウィンドウや GDI は使わない。マスの矩形、文字の送り、タイルの転送元を計算する。
 * Linux の clang-query はこのヘッダを単独で解析する。windows.h はここには置かない。
 */

#include <cstdint>
#include <string_view>
#include <vector>

//! タイルとフォントの寸法、クライアント領域の左上余白
struct TermPixelMetrics {
    int tile_width = 0;
    int tile_height = 0;
    int origin_x = 0; //!< クライアント領域の左余白
    int origin_y = 0; //!< クライアント領域の上余白
    int font_width = 0;
    int font_height = 0;
};

//! 画素座標の矩形。右と下は含まない
struct TermPixelRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

//! 描画する 1 文字。text は呼び出し元の文字列を指す
struct TermTextGlyph {
    std::string_view text;
    TermPixelRect rect{};
    bool wide = false; //!< 2 マス分の文字
    bool wall = false; //!< パターンで塗る壁
};

//! 文字の配置と、描画後に再描画へ渡す矩形
struct TermTextPlacement {
    std::vector<TermTextGlyph> glyphs;
    /*!
     * 左上はマスの外枠へ戻す。右下は最後の文字を送った後の位置のままにする。
     * 文字が無いときは、最初の文字枠の右下のままにする。
     */
    TermPixelRect refresh{};
};

//! タイル画像の中の 1 マス
struct TermBitmapPoint {
    int bitmap_column = 0;
    int bitmap_row = 0;
    int source_x = 0;
    int source_y = 0;
};

//! 転送先の幅と高さ
struct TermTileSize {
    int width = 0;
    int height = 0;
};

TermPixelRect cell_pixel_rect(const TermPixelMetrics &metrics, int column, int row, int column_count, int row_count);
TermPixelRect inverted_area_rect(const TermPixelMetrics &metrics, int column, int row, int column_count, int row_count);
TermTextPlacement place_text_glyphs(const TermPixelMetrics &metrics, int column, int row, std::string_view text, bool big_tile);
TermBitmapPoint tile_bitmap_point(uint8_t attribute, char character, int cell_width, int cell_height);
TermTileSize advance_masked_tile_size(TermTileSize destination, int source_cell_width, int source_cell_height, int source_tile_width, int source_tile_height);
int original_tile_font_height(int destination_cell_height, int destination_width);
int original_tile_zoom_font_height(int base_height, int destination_cell_width);
char original_tile_glyph_character(char character);
