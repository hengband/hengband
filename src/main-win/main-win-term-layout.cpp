/*!
 * @file main-win-term-layout.cpp
 * @brief ターミナル描画の画素配置
 * @details ウィンドウや GDI、ゲームの大域状態は参照しない。
 */

#include "main-win/main-win-term-layout.h"
#include "locale/multibyte-char.h"
#include <algorithm>

/*!
 * @brief マスの範囲を画素の矩形にする
 * @param metrics タイル寸法とクライアント領域の左上余白
 * @param column 左端の桁
 * @param row 上端の行
 * @param column_count 桁数
 * @param row_count 行数
 * @return 左上を含み、右下を含まない矩形
 */
TermPixelRect cell_pixel_rect(const TermPixelMetrics &metrics, int column, int row, int column_count, int row_count)
{
    TermPixelRect rect;
    rect.left = column * metrics.tile_width + metrics.origin_x;
    rect.top = row * metrics.tile_height + metrics.origin_y;
    rect.right = rect.left + column_count * metrics.tile_width;
    rect.bottom = rect.top + row_count * metrics.tile_height;
    return rect;
}

/*!
 * @brief 反転表示の矩形を求める
 * @param metrics タイル寸法とクライアント領域の左上余白
 * @param column 左端の桁
 * @param row 上端の行
 * @param column_count 桁数
 * @param row_count 行数
 * @return マスの矩形から右と下を 1 画素ずつ縮めた矩形
 * @details PatBlt に渡す幅と高さが、マスの画素寸法より 1 小さい。
 */
TermPixelRect inverted_area_rect(const TermPixelMetrics &metrics, int column, int row, int column_count, int row_count)
{
    auto rect = cell_pixel_rect(metrics, column, row, column_count, row_count);
    rect.right -= 1;
    rect.bottom -= 1;
    return rect;
}

/*!
 * @brief 文字列を、描画する文字と再描画矩形へ分ける
 * @param metrics タイルとフォントの寸法、クライアント領域の左上余白
 * @param column 左端の桁
 * @param row 行
 * @param text マスへ並べた文字列。2 マスの文字は文字全体が 1 度だけ入る
 * @param big_tile ビッグタイルのとき true。黒四角を壁として塗る
 * @return 文字ごとの矩形と、描画後に再描画へ渡す矩形
 * @details
 * 文字枠はマスの中央へフォントを置く。2 マスの文字は描く間だけフォント幅を足し、送るときは 2 マス進める。
 * 再描画矩形の左上はマスの外枠へ戻し、右下は最後の文字を送った後の位置のままにする。
 * 文字が無いときは、最初の文字枠の右下のままにする。マス数はこの矩形に影響しない。
 * 返す text は引数 text の中を指す。
 */
TermTextPlacement place_text_glyphs(const TermPixelMetrics &metrics, int column, int row, std::string_view text, bool big_tile)
{
    TermTextPlacement placement;
    auto rect = cell_pixel_rect(metrics, column, row, 1, 1);
    const auto origin_left = rect.left;
    const auto origin_top = rect.top;
    rect.left += (metrics.tile_width - metrics.font_width) / 2;
    rect.right = rect.left + metrics.font_width;
    rect.top += (metrics.tile_height - metrics.font_height) / 2;
    rect.bottom = rect.top + metrics.font_height;

    // 先頭バイトで文字の長さを決める。英語版では常に 1 バイト。
    for (size_t pos = 0; pos < text.length();) {
        const auto glyph = text.substr(pos, mb_char_length_at(text, pos));
        pos += glyph.length();
        const auto wide = glyph.length() > 1;
        if (wide) {
            rect.right += metrics.font_width;
        }

        const auto wall = (big_tile && (glyph == "■")) || (glyph.front() == 127);
        placement.glyphs.push_back({ glyph, rect, wide, wall });

        if (wide) {
            rect.right -= metrics.font_width;
        }

        const auto cells = wide ? 2 : 1;
        rect.left += cells * metrics.tile_width;
        rect.right += cells * metrics.tile_width;
    }

    rect.left = origin_left;
    rect.top = origin_top;
    placement.refresh = rect;
    return placement;
}

/*!
 * @brief 属性と文字の下位 7 ビットから、タイル画像の転送元を求める
 * @param attribute 属性。上位ビットは絵であることを示す
 * @param character 文字。上位ビットは絵であることを示す
 * @param cell_width 画像の中の 1 マスの幅
 * @param cell_height 画像の中の 1 マスの高さ
 * @return 画像の中の桁、行、転送元の画素
 */
TermBitmapPoint tile_bitmap_point(uint8_t attribute, char character, int cell_width, int cell_height)
{
    const auto bitmap_column = character & 0x7F;
    const auto bitmap_row = attribute & 0x7F;
    return { bitmap_column, bitmap_row, bitmap_column * cell_width, bitmap_row * cell_height };
}

/*!
 * @brief マスク付きタイルの転送先を、画像のマス寸法へ整数除算で近づける
 * @param destination 直前の転送先。初回はタイルの描画寸法
 * @param source_cell_width 画像の中の 1 マスの幅
 * @param source_cell_height 画像の中の 1 マスの高さ
 * @param source_tile_width 画像のタイル幅
 * @param source_tile_height 画像のタイル高さ
 * @return 次のマスへ持ち越す転送先
 * @details 割り算は切り捨てる。呼び出し側は結果を次のマスへ渡す。毎マス元の寸法には戻さない。
 */
TermTileSize advance_masked_tile_size(TermTileSize destination, int source_cell_width, int source_cell_height, int source_tile_width, int source_tile_height)
{
    destination.width = destination.width * source_cell_width / source_tile_width;
    destination.height = destination.height * source_cell_height / source_tile_height;
    return destination;
}

/*!
 * @brief Original タイルの字形フォントの高さを求める
 * @param destination_cell_height マスの描画高さ
 * @param destination_width 描画幅。ビッグタイルならマス幅の 2 倍
 * @return 8 以上のフォント高さ
 */
int original_tile_font_height(int destination_cell_height, int destination_width)
{
    return std::max(8, std::min<int>(destination_cell_height - 4, destination_width));
}

/*!
 * @brief 拡大した Original タイルの字形フォントの高さを求める
 * @param base_height 拡大前のマスの描画高さ
 * @param destination_cell_width マスの描画幅
 * @return 8 以上のフォント高さ
 */
int original_tile_zoom_font_height(int base_height, int destination_cell_width)
{
    return std::max(8, std::min<int>(base_height * 2 - 4, destination_cell_width * 4));
}

/*!
 * @brief Original タイルの字形から、描画に使う 1 バイトを取り出す
 * @param character 前景の文字。上位ビットは絵であることを示す
 * @return 下位 7 ビット
 */
char original_tile_glyph_character(char character)
{
    return static_cast<char>(character & 0x7f);
}
