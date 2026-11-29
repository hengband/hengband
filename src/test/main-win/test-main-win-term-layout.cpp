/*!
 * @brief ターミナル描画の画素配置のテスト
 * @details ウィンドウや GDI は使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-term-layout.h"

#include <doctest/doctest.h>

#include <string_view>

namespace {

TermPixelMetrics test_metrics()
{
    return { 10, 10, 2, 2, 8, 8 };
}

void check_rect(const TermPixelRect &actual, int left, int top, int right, int bottom)
{
    CHECK_EQ(actual.left, left);
    CHECK_EQ(actual.top, top);
    CHECK_EQ(actual.right, right);
    CHECK_EQ(actual.bottom, bottom);
}

}

TEST_CASE("Term layout places a cell block inside the window padding")
{
    const auto metrics = test_metrics();
    check_rect(cell_pixel_rect(metrics, 3, 4, 1, 1), 32, 42, 42, 52);
    check_rect(cell_pixel_rect(metrics, 3, 4, 2, 1), 32, 42, 52, 52);
    check_rect(cell_pixel_rect(metrics, 3, 4, 4, 2), 32, 42, 72, 62);
}

TEST_CASE("Term layout shrinks an inverted area by one pixel on the right and bottom")
{
    const auto metrics = test_metrics();
    check_rect(inverted_area_rect(metrics, 3, 4, 1, 1), 32, 42, 41, 51);
    check_rect(inverted_area_rect(metrics, 3, 4, 4, 2), 32, 42, 71, 61);
}

TEST_CASE("Term layout centers a glyph with integer inset")
{
    const TermPixelMetrics metrics{ 11, 11, 0, 0, 8, 8 };
    const auto placement = place_text_glyphs(metrics, 0, 0, "A", false);
    REQUIRE_EQ(placement.glyphs.size(), 1);
    check_rect(placement.glyphs[0].rect, 1, 1, 9, 9);
    check_rect(placement.refresh, 0, 0, 20, 9);
}

TEST_CASE("Term layout leaves the refresh rect at the position after the last glyph advance")
{
    const auto placement = place_text_glyphs(test_metrics(), 0, 0, "Ab", false);
    REQUIRE_EQ(placement.glyphs.size(), 2);
    CHECK_EQ(placement.glyphs[0].text, "A");
    CHECK_UNARY_FALSE(placement.glyphs[0].wide);
    CHECK_UNARY_FALSE(placement.glyphs[0].wall);
    check_rect(placement.glyphs[0].rect, 3, 3, 11, 11);
    CHECK_EQ(placement.glyphs[1].text, "b");
    check_rect(placement.glyphs[1].rect, 13, 3, 21, 11);
    // 左上はマスの外枠。右下は 2 文字を送った後なので、最後の文字枠の右より 1 マス分大きい。
    check_rect(placement.refresh, 2, 2, 31, 11);
}

TEST_CASE("Term layout keeps an empty string refresh rect at the first glyph box")
{
    const auto placement = place_text_glyphs(test_metrics(), 0, 0, "", false);
    CHECK_EQ(placement.glyphs.size(), 0);
    check_rect(placement.refresh, 2, 2, 11, 11);
}

TEST_CASE("Term layout treats character 127 as a wall on one cell")
{
    const auto placement = place_text_glyphs(test_metrics(), 0, 0, "\x7fZ", false);
    REQUIRE_EQ(placement.glyphs.size(), 2);
    CHECK_UNARY(placement.glyphs[0].wall);
    CHECK_UNARY_FALSE(placement.glyphs[0].wide);
    check_rect(placement.glyphs[0].rect, 3, 3, 11, 11);
    CHECK_UNARY_FALSE(placement.glyphs[1].wall);
    check_rect(placement.glyphs[1].rect, 13, 3, 21, 11);
}

#ifdef JP

TEST_CASE("Term layout places a Japanese wide character across two cells")
{
    const auto placement = place_text_glyphs(test_metrics(), 0, 0, "あA", false);
    REQUIRE_EQ(placement.glyphs.size(), 2);
    CHECK_EQ(placement.glyphs[0].text, "あ");
    CHECK_UNARY(placement.glyphs[0].wide);
    CHECK_UNARY_FALSE(placement.glyphs[0].wall);
    check_rect(placement.glyphs[0].rect, 3, 3, 19, 11);
    CHECK_EQ(placement.glyphs[1].text, "A");
    CHECK_UNARY_FALSE(placement.glyphs[1].wide);
    check_rect(placement.glyphs[1].rect, 23, 3, 31, 11);
    check_rect(placement.refresh, 2, 2, 41, 11);
}

TEST_CASE("Term layout treats a Japanese square as a wall only for big tiles")
{
    const auto plain = place_text_glyphs(test_metrics(), 0, 0, "■", false);
    REQUIRE_EQ(plain.glyphs.size(), 1);
    CHECK_UNARY(plain.glyphs[0].wide);
    CHECK_UNARY_FALSE(plain.glyphs[0].wall);
    check_rect(plain.glyphs[0].rect, 3, 3, 19, 11);

    const auto big = place_text_glyphs(test_metrics(), 0, 0, "■", true);
    REQUIRE_EQ(big.glyphs.size(), 1);
    CHECK_UNARY(big.glyphs[0].wide);
    CHECK_UNARY(big.glyphs[0].wall);
    check_rect(big.glyphs[0].rect, 3, 3, 19, 11);
}

#endif

TEST_CASE("Term layout shrinks a masked tile with integer division on each cell")
{
    const auto once = advance_masked_tile_size({ 20, 16 }, 8, 8, 16, 16);
    CHECK_EQ(once.width, 10);
    CHECK_EQ(once.height, 8);
    const auto twice = advance_masked_tile_size(once, 8, 8, 16, 16);
    CHECK_EQ(twice.width, 5);
    CHECK_EQ(twice.height, 4);

    const auto truncated = advance_masked_tile_size({ 15, 15 }, 10, 10, 16, 16);
    CHECK_EQ(truncated.width, 9);
    CHECK_EQ(truncated.height, 9);
}

TEST_CASE("Term layout reads a tile bitmap point from the low seven bits")
{
    const auto point = tile_bitmap_point(0xA3, static_cast<char>(0xC5), 8, 16);
    CHECK_EQ(point.bitmap_column, 0x45);
    CHECK_EQ(point.bitmap_row, 0x23);
    CHECK_EQ(point.source_x, 0x45 * 8);
    CHECK_EQ(point.source_y, 0x23 * 16);
}

TEST_CASE("Term layout clamps original tile font heights")
{
    CHECK_EQ(original_tile_font_height(20, 16), 16);
    CHECK_EQ(original_tile_font_height(10, 6), 8);
    CHECK_EQ(original_tile_zoom_font_height(20, 8), 32);
    CHECK_EQ(original_tile_zoom_font_height(6, 1), 8);
}

TEST_CASE("Term layout clears the high bit of an original tile glyph")
{
    CHECK_EQ(original_tile_glyph_character(static_cast<char>(0xE5)), static_cast<char>(0x65));
    CHECK_EQ(original_tile_glyph_character('A'), 'A');
}

#endif
