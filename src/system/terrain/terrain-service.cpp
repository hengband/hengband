/*!
 * @file terrain-service.cpp
 * @brief 地形の表示シンボルの明暗を作る
 */

#include "system/terrain/terrain-service.h"
#include "grid/lighting-colors-table.h"

namespace {
/*!
 * @brief 文字表示の明暗を、標準の文字色から作る
 * @param symbols 作り直すシンボル
 */
void reset_lighting_ascii(TerrainSymbols &symbols)
{
    const auto color_standard = symbols.at(F_LIT_STANDARD).color;
    const auto character_standard = symbols.at(F_LIT_STANDARD).character;
    symbols.at(F_LIT_LITE).color = lighting_colours[color_standard & 0x0f][0];
    symbols.at(F_LIT_DARK).color = lighting_colours[color_standard & 0x0f][1];
    for (auto i = F_LIT_NS_BEGIN; i < F_LIT_MAX; i++) {
        symbols.at(i).character = character_standard;
    }
}

/*!
 * @brief タイル表示の明暗を、標準の記号から作る
 * @param symbols 作り直すシンボル
 */
void reset_lighting_graphics(TerrainSymbols &symbols)
{
    const auto color_standard = symbols.at(F_LIT_STANDARD).color;
    const auto character_standard = symbols.at(F_LIT_STANDARD).character;
    for (auto i = F_LIT_NS_BEGIN; i < F_LIT_MAX; i++) {
        symbols.at(i).color = color_standard;
    }

    symbols.at(F_LIT_LITE).character = character_standard + 2;
    symbols.at(F_LIT_DARK).character = character_standard + 1;
}
}

/*!
 * @brief 標準の表示シンボルから、明るいときと暗いときのシンボルを作る
 * @param symbols 作り直すシンボル
 */
void TerrainService::apply_lighting(TerrainSymbols &symbols)
{
    if (symbols.at(F_LIT_STANDARD).is_ascii_graphics()) {
        reset_lighting_ascii(symbols);
        return;
    }

    reset_lighting_graphics(symbols);
}
