/*!
 * @brief ターミナル描画の分岐のテスト
 * @details ウィンドウや GDI は使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-term-draw.h"

#include <doctest/doctest.h>

#include <string_view>
#include <vector>

namespace {

TermPixelMetrics metrics_of(int tile_width, int tile_height, int origin_x, int origin_y)
{
    return { tile_width, tile_height, origin_x, origin_y, tile_width, tile_height };
}

TermTileSource source_of(int cell_width, int cell_height, int tile_width, int tile_height, int offset_x, int offset_y, bool has_mask)
{
    return { cell_width, cell_height, tile_width, tile_height, offset_x, offset_y, has_mask };
}

std::vector<TermTileBlit> planned(const TermPixelMetrics &metrics, const TermTileSource &source, int column, int row, bool big_tile, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters, const std::vector<uint8_t> &background_attributes, std::string_view background_characters)
{
    const TermTileBlitPlan plan{ metrics, source, column, row, big_tile };
    return plan.blits(foreground_attributes, foreground_characters, background_attributes, background_characters);
}

std::vector<TermTileBlit> blits_for(const TermPixelMetrics &metrics, const TermTileSource &source, int column, int row, bool big_tile, std::string_view characters)
{
    const std::vector<uint8_t> foreground{ 0x81, 0x83 };
    const std::vector<uint8_t> background{ 0x82, 0x82 };
    return planned(metrics, source, column, row, big_tile, foreground, characters, background, characters);
}

}

TEST_CASE("Big cursor covers two columns, or the whole zoomed block")
{
    const auto normal = CursorBlock{ 5, 6, 1, 2, 1, 1 }.span();
    CHECK_EQ(normal.column, 5);
    CHECK_EQ(normal.row, 6);
    CHECK_EQ(normal.columns, 2);
    CHECK_EQ(normal.rows, 1);

    const auto wide = CursorBlock{ 5, 6, 1, 2, 4, 1 }.span();
    CHECK_EQ(wide.column, 5);
    CHECK_EQ(wide.row, 6);
    CHECK_EQ(wide.columns, 2);
    CHECK_EQ(wide.rows, 1);

    const auto zoomed = CursorBlock{ 5, 6, 1, 2, 4, 2 }.span();
    CHECK_EQ(zoomed.column, 1);
    CHECK_EQ(zoomed.row, 2);
    CHECK_EQ(zoomed.columns, 4);
    CHECK_EQ(zoomed.rows, 2);
}

TEST_CASE("Original terrain paint prefers a monster, then a glyph, then a different foreground")
{
    CHECK_EQ(static_cast<int>(OriginalTerrainCell{ true, true, true }.paint()), static_cast<int>(OriginalTerrainPaint::Monster));
    CHECK_EQ(static_cast<int>(OriginalTerrainCell{ false, true, true }.paint()), static_cast<int>(OriginalTerrainPaint::Glyph));
    CHECK_EQ(static_cast<int>(OriginalTerrainCell{ false, false, true }.paint()), static_cast<int>(OriginalTerrainPaint::Foreground));
    CHECK_EQ(static_cast<int>(OriginalTerrainCell{ false, false, false }.paint()), static_cast<int>(OriginalTerrainPaint::Background));
}

TEST_CASE("Original terrain extent uses a zoomed font only for a four by two block")
{
    const auto cell = OriginalTerrainBlock{ 10, 12, 1, 1 }.extent();
    CHECK_EQ(cell.width, 10);
    CHECK_EQ(cell.height, 12);
    CHECK_UNARY_FALSE(cell.zoomed_font);

    const auto wide = OriginalTerrainBlock{ 10, 12, 4, 1 }.extent();
    CHECK_EQ(wide.width, 40);
    CHECK_EQ(wide.height, 12);
    CHECK_UNARY_FALSE(wide.zoomed_font);

    const auto zoomed = OriginalTerrainBlock{ 10, 12, 4, 2 }.extent();
    CHECK_EQ(zoomed.width, 40);
    CHECK_EQ(zoomed.height, 24);
    CHECK_UNARY(zoomed.zoomed_font);
}

TEST_CASE("Masked tile blits carry the fitted size into the next cell")
{
    const auto metrics = metrics_of(10, 10, 0, 0);
    const auto source = source_of(8, 8, 16, 16, 0, 0, true);
    const auto blits = blits_for(metrics, source, 0, 0, false, "\x02\x04");
    REQUIRE_EQ(blits.size(), 2);

    CHECK_EQ(static_cast<int>(blits[0].op), static_cast<int>(TermTileBlit::Op::StretchMaskBoth));
    CHECK_UNARY(blits[0].stretch);
    CHECK_EQ(blits[0].dest_x, 0);
    CHECK_EQ(blits[0].dest_y, 0);
    CHECK_EQ(blits[0].dest_width, 5);
    CHECK_EQ(blits[0].dest_height, 5);
    CHECK_EQ(blits[0].foreground_source_x, 16);
    CHECK_EQ(blits[0].foreground_source_y, 8);
    CHECK_EQ(blits[0].background_source_x, 16);
    CHECK_EQ(blits[0].background_source_y, 16);

    CHECK_EQ(static_cast<int>(blits[1].op), static_cast<int>(TermTileBlit::Op::StretchMaskBoth));
    CHECK_EQ(blits[1].dest_x, 10);
    CHECK_EQ(blits[1].dest_width, 2);
    CHECK_EQ(blits[1].dest_height, 2);
    CHECK_EQ(blits[1].foreground_source_x, 32);
    CHECK_EQ(blits[1].foreground_source_y, 24);
    CHECK_EQ(blits[1].background_source_x, 32);
    CHECK_EQ(blits[1].background_source_y, 16);
}

TEST_CASE("Masked tile blits stay exact when the fitted size matches the source tile")
{
    const auto metrics = metrics_of(8, 8, 2, 2);
    const auto source = source_of(8, 8, 8, 8, 1, 2, true);
    const std::vector<uint8_t> attributes{ 0x81, 0x81 };
    const auto blits = planned(metrics, source, 3, 4, false, attributes, "\x02\x02", attributes, "\x02\x02");
    REQUIRE_EQ(blits.size(), 2);

    CHECK_EQ(static_cast<int>(blits[0].op), static_cast<int>(TermTileBlit::Op::ExactMask));
    CHECK_UNARY_FALSE(blits[0].stretch);
    CHECK_EQ(blits[0].dest_x, 27);
    CHECK_EQ(blits[0].dest_y, 36);
    CHECK_EQ(blits[0].dest_width, 8);
    CHECK_EQ(blits[0].dest_height, 8);
    CHECK_EQ(static_cast<int>(blits[1].op), static_cast<int>(TermTileBlit::Op::ExactMask));
    CHECK_EQ(blits[1].dest_x, 35);
    CHECK_EQ(blits[1].dest_width, 8);
    CHECK_EQ(blits[1].dest_height, 8);
}

TEST_CASE("Masked tile blits skip the foreground when it is the same bitmap point")
{
    const auto metrics = metrics_of(10, 10, 0, 0);
    const auto source = source_of(8, 8, 16, 16, 0, 0, true);
    const std::vector<uint8_t> attributes{ 0x81 };
    const auto blits = planned(metrics, source, 0, 0, false, attributes, "\x02", attributes, "\x02");
    REQUIRE_EQ(blits.size(), 1);
    CHECK_EQ(static_cast<int>(blits[0].op), static_cast<int>(TermTileBlit::Op::StretchMaskBackground));
    CHECK_UNARY(blits[0].stretch);
    CHECK_EQ(blits[0].dest_width, 5);
    CHECK_EQ(blits[0].dest_height, 5);
    CHECK_EQ(blits[0].foreground_source_x, blits[0].background_source_x);
    CHECK_EQ(blits[0].foreground_source_y, blits[0].background_source_y);
}

TEST_CASE("Unmasked tile blits copy exactly, or stretch a big tile without carrying the width")
{
    const auto exact_source = source_of(8, 8, 8, 8, 0, 0, false);
    const std::vector<uint8_t> attributes{ 0x81 };
    const auto exact = planned(metrics_of(8, 8, 0, 0), exact_source, 0, 0, false, attributes, "\x02", {}, {});
    REQUIRE_EQ(exact.size(), 1);
    CHECK_EQ(static_cast<int>(exact[0].op), static_cast<int>(TermTileBlit::Op::ExactCopy));
    CHECK_UNARY_FALSE(exact[0].stretch);
    CHECK_EQ(exact[0].dest_x, 0);
    CHECK_EQ(exact[0].dest_y, 0);
    CHECK_EQ(exact[0].dest_width, 8);
    CHECK_EQ(exact[0].dest_height, 8);
    CHECK_EQ(exact[0].foreground_source_x, 16);
    CHECK_EQ(exact[0].foreground_source_y, 8);

    const auto stretched = planned(metrics_of(10, 12, 0, 0), source_of(8, 8, 8, 8, 3, 4, false), 1, 0, true, attributes, "\x02\x03", {}, {});
    REQUIRE_EQ(stretched.size(), 1);
    CHECK_EQ(static_cast<int>(stretched[0].op), static_cast<int>(TermTileBlit::Op::StretchCopy));
    CHECK_UNARY(stretched[0].stretch);
    CHECK_EQ(stretched[0].dest_x, 13);
    CHECK_EQ(stretched[0].dest_y, 4);
    CHECK_EQ(stretched[0].dest_width, 20);
    CHECK_EQ(stretched[0].dest_height, 12);

    const std::vector<uint8_t> two{ 0x81, 0x81 };
    const auto cells = planned(metrics_of(10, 12, 0, 0), source_of(8, 8, 8, 8, 3, 4, false), 1, 0, true, two, "\x02\x03", {}, {});
    REQUIRE_EQ(cells.size(), 2);
    CHECK_EQ(cells[0].dest_x, 13);
    CHECK_EQ(cells[0].dest_width, 20);
    CHECK_EQ(cells[1].dest_x, 23);
    CHECK_EQ(cells[1].dest_width, 20);
    CHECK_EQ(cells[1].dest_height, 12);
    CHECK_EQ(static_cast<int>(cells[1].op), static_cast<int>(TermTileBlit::Op::StretchCopy));
}

TEST_CASE("Tile blit planning returns nothing for an empty run")
{
    const auto blits = planned(metrics_of(8, 8, 0, 0), source_of(8, 8, 8, 8, 0, 0, true), 0, 0, false, {}, {}, {}, {});
    CHECK_EQ(blits.size(), 0);
}

#endif
