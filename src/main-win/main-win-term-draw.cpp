/*!
 * @file main-win-term-draw.cpp
 * @brief ターミナル描画の分岐
 * @details ウィンドウや GDI、ゲームの大域状態は参照しない。
 */

#include "main-win/main-win-term-draw.h"

/*!
 * @brief 大きなカーソルが覆うマスを決める
 * @return 通常は 2 桁 1 行。4 桁 2 行のブロックは左上からその全体
 */
BigCursorSpan CursorBlock::span() const
{
    const auto zoomed = this->width == 4 && this->height == 2;
    BigCursorSpan result;
    result.columns = zoomed ? 4 : 2;
    result.rows = zoomed ? 2 : 1;
    result.column = zoomed ? this->origin_column : this->column;
    result.row = zoomed ? this->origin_row : this->row;
    return result;
}

/*!
 * @brief Original 地形で、背景のあとに描くものを決める
 * @return モンスター、字形、前景タイルの順で先にあるものを使う
 */
OriginalTerrainPaint OriginalTerrainCell::paint() const
{
    if (this->monster_tile) {
        return OriginalTerrainPaint::Monster;
    }
    if (this->has_glyph) {
        return OriginalTerrainPaint::Glyph;
    }
    if (this->foreground_differs) {
        return OriginalTerrainPaint::Foreground;
    }
    return OriginalTerrainPaint::Background;
}

/*!
 * @brief Original 地形の 1 マスの描画寸法を決める
 * @return 幅と高さ。4 桁 2 行のときだけ拡大用フォント
 */
OriginalTerrainExtent OriginalTerrainBlock::extent() const
{
    OriginalTerrainExtent result;
    result.width = this->cell_width * this->block_width;
    result.height = this->base_height * this->block_height;
    result.zoomed_font = this->block_width == 4 && this->block_height == 2;
    return result;
}

/*!
 * @brief タイル描画の転送を、マスの並び順に決める
 * @param foreground_attributes 前景の属性。要素数がマス数
 * @param foreground_characters 前景の文字。属性と同じ順
 * @param background_attributes 背景の属性
 * @param background_characters 背景の文字
 * @return 1 マスごとの転送。マスク付きの寸法は次のマスへ持ち越す
 * @details 伸縮が要るマスでは stretch を立てる。画像のタイル寸法と一致するマスクは等倍のままにする。
 */
std::vector<TermTileBlit> TermTileBlitPlan::blits(const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters) const
{
    std::vector<TermTileBlit> results;
    const auto cell_count = static_cast<int>(foreground_attributes.size());
    auto destination_width = this->metrics.tile_width;
    if (this->big_tile) {
        destination_width *= 2;
    }
    auto destination_height = this->metrics.tile_height;
    const auto destination_cell_width = this->metrics.tile_width;
    const auto origin = cell_pixel_rect(this->metrics, this->column, this->row, 1, 1);
    auto destination_x = origin.left + this->source.offset_x;
    const auto destination_y = origin.top + this->source.offset_y;

    for (int i = 0; i < cell_count; ++i, destination_x += destination_cell_width) {
        const auto foreground = tile_bitmap_point(foreground_attributes[i], foreground_characters[i], this->source.cell_width, this->source.cell_height);
        TermTileBlit blit;
        blit.dest_x = destination_x;
        blit.dest_y = destination_y;
        blit.foreground_source_x = foreground.source_x;
        blit.foreground_source_y = foreground.source_y;
        blit.source_cell_width = this->source.cell_width;
        blit.source_cell_height = this->source.cell_height;

        if (this->source.has_mask) {
            const auto background = tile_bitmap_point(background_attributes[i], background_characters[i], this->source.cell_width, this->source.cell_height);
            blit.background_source_x = background.source_x;
            blit.background_source_y = background.source_y;
            const auto fitted = advance_masked_tile_size({ destination_width, destination_height }, this->source.cell_width, this->source.cell_height, this->source.tile_width, this->source.tile_height);
            destination_width = fitted.width;
            destination_height = fitted.height;
            blit.dest_width = destination_width;
            blit.dest_height = destination_height;
            const auto differs = foreground.source_x != background.source_x || foreground.source_y != background.source_y;
            if (this->source.tile_width == destination_width && this->source.tile_height == destination_height) {
                blit.op = TermTileBlit::Op::ExactMask;
            } else if (differs) {
                blit.op = TermTileBlit::Op::StretchMaskBoth;
                blit.stretch = true;
            } else {
                blit.op = TermTileBlit::Op::StretchMaskBackground;
                blit.stretch = true;
            }
            results.push_back(blit);
            continue;
        }

        blit.dest_width = destination_width;
        blit.dest_height = destination_height;
        if (this->source.cell_width == destination_width && this->source.cell_height == destination_height) {
            blit.op = TermTileBlit::Op::ExactCopy;
        } else {
            blit.op = TermTileBlit::Op::StretchCopy;
            blit.stretch = true;
        }
        results.push_back(blit);
    }

    return results;
}
