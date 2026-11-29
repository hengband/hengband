#pragma once
/*!
 * @file main-win-term-draw.h
 * @brief ターミナル描画の分岐
 * @details
 * ウィンドウや GDI は使わない。カーソル、タイル転送、Original 地形の描き分けは、
 * それぞれの状態を持つ型が決める。Linux の clang-query はこのヘッダを単独で解析する。
 */

#include "main-win/main-win-term-layout.h"

#include <string_view>
#include <vector>

//! 大きなカーソルが覆うマス。拡大中はブロックの左上から 4 桁 2 行
struct BigCursorSpan {
    int column = 0;
    int row = 0;
    int columns = 0;
    int rows = 0;
};

//! カーソルのあるマスと、そこが属するタイルブロック
struct CursorBlock {
    int column = 0;
    int row = 0;
    int origin_column = 0;
    int origin_row = 0;
    int width = 0;
    int height = 0;

    BigCursorSpan span() const;
};

//! マスクの有無に依らない、1 マス分のタイル転送
struct TermTileBlit {
    enum class Op {
        ExactCopy,
        StretchCopy,
        ExactMask,
        StretchMaskBackground,
        StretchMaskBoth,
    };

    Op op = Op::ExactCopy;
    bool stretch = false; //!< StretchBlt の前に伸縮モードを指定する
    int dest_x = 0;
    int dest_y = 0;
    int dest_width = 0;
    int dest_height = 0;
    int foreground_source_x = 0;
    int foreground_source_y = 0;
    int background_source_x = 0;
    int background_source_y = 0;
    int source_cell_width = 0;
    int source_cell_height = 0;
};

//! タイル画像のマス寸法と、クライアント座標へのずれ
struct TermTileSource {
    int cell_width = 0;
    int cell_height = 0;
    int tile_width = 0;
    int tile_height = 0;
    int offset_x = 0;
    int offset_y = 0;
    bool has_mask = false;
};

//! 描画先とタイル画像から、マスごとの転送を決める
struct TermTileBlitPlan {
    TermPixelMetrics metrics{};
    TermTileSource source{};
    int column = 0;
    int row = 0;
    bool big_tile = false;

    std::vector<TermTileBlit> blits(const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters) const;
};

//! Original 地形で、背景タイルのあとに足す描画
enum class OriginalTerrainPaint {
    Background,
    Monster,
    Glyph,
    Foreground,
};

//! Original 地形の 1 マスで、背景のあとに何を足すかを決める材料
struct OriginalTerrainCell {
    bool monster_tile = false;
    bool has_glyph = false;
    bool foreground_differs = false;

    OriginalTerrainPaint paint() const;
};

//! Original 地形の 1 マスの描画幅と、拡大用フォントを使うか
struct OriginalTerrainExtent {
    int width = 0;
    int height = 0;
    bool zoomed_font = false;
};

//! Original 地形の、拡大前の寸法とタイルブロック
struct OriginalTerrainBlock {
    int cell_width = 0;
    int base_height = 0;
    int block_width = 0;
    int block_height = 0;

    OriginalTerrainExtent extent() const;
};
