/*!
 * @file terrain-service.cpp
 * @brief 地形定義と表示設定の明暗を、それぞれのリポジトリ経由で作る
 */

#include "system/terrain/terrain-service.h"
#include "grid/lighting-colors-table.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-list.h"

namespace {
/*!
 * @brief 文字表示の明暗を、標準の文字色から作る
 * @param symbols 作り直すシンボル
 */
void reset_lighting_ascii(std::flat_map<FeatureLighting, DisplaySymbol> &symbols)
{
    const auto color_standard = symbols.at(FeatureLighting::STANDARD).color;
    const auto character_standard = symbols.at(FeatureLighting::STANDARD).character;
    const auto &lit_colors = lighting_colours.at(static_cast<TERM_COLOR>(color_standard & 0x0f));
    symbols.at(FeatureLighting::LITE).color = lit_colors.at(FeatureLighting::LITE);
    symbols.at(FeatureLighting::DARK).color = lit_colors.at(FeatureLighting::DARK);
    for (const auto i : NONSTANDARD_FEATURE_LIGHTINGS) {
        symbols.at(i).character = character_standard;
    }
}

/*!
 * @brief タイル表示の明暗を、標準の記号から作る
 * @param symbols 作り直すシンボル
 */
void reset_lighting_graphics(std::flat_map<FeatureLighting, DisplaySymbol> &symbols)
{
    const auto color_standard = symbols.at(FeatureLighting::STANDARD).color;
    const auto character_standard = symbols.at(FeatureLighting::STANDARD).character;
    for (const auto i : NONSTANDARD_FEATURE_LIGHTINGS) {
        symbols.at(i).color = color_standard;
    }

    symbols.at(FeatureLighting::LITE).character = character_standard + 2;
    symbols.at(FeatureLighting::DARK).character = character_standard + 1;
}

/*!
 * @brief 標準の表示シンボルから、明るいときと暗いときのシンボルを作る
 * @param symbols 作り直すシンボル
 */
void apply_lighting(std::flat_map<FeatureLighting, DisplaySymbol> &symbols)
{
    if (symbols.at(FeatureLighting::STANDARD).is_ascii_graphics()) {
        reset_lighting_ascii(symbols);
        return;
    }

    reset_lighting_graphics(symbols);
}
}

/*!
 * @brief 定義の表示シンボルの明暗を、標準から作り直す
 * @param terrain_id 地形ID。定義は TerrainList から取る
 * @details 地形 JSON の初期化でだけ呼ぶ。プレイ中に定義を書き換えると、JSON の内容とずれる。
 */
void TerrainService::apply_defined_lighting(short terrain_id)
{
    auto &definition = TerrainList::get_instance().get_terrain(terrain_id);
    apply_lighting(definition.symbol_definitions);
}

/*!
 * @brief 設定した表示シンボルの明暗を、その標準から作り直す
 * @param terrain_id 地形ID。設定は TerrainConfigs から取る
 */
void TerrainService::apply_configured_lighting(short terrain_id)
{
    auto &config = TerrainConfigs::get_instance().get_config(terrain_id);
    apply_lighting(config.get_symbols());
}
