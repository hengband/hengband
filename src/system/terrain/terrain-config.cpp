/*!
 * @file terrain-config.cpp
 * @brief プレイヤーが変えた地形の表示シンボル
 */

#include "system/terrain/terrain-config.h"

TerrainConfig::TerrainConfig(const std::flat_map<FeatureLighting, DisplaySymbol> &symbols)
    : symbols(symbols)
{
}

/*!
 * @brief 照明ごとの表示シンボルを返す
 */
std::flat_map<FeatureLighting, DisplaySymbol> &TerrainConfig::get_symbols()
{
    return this->symbols;
}

/*!
 * @brief 照明ごとの表示シンボルを返す
 */
const std::flat_map<FeatureLighting, DisplaySymbol> &TerrainConfig::get_symbols() const
{
    return this->symbols;
}

/*!
 * @brief 指定した照明の表示シンボルを返す
 * @param lighting 照明状態
 */
DisplaySymbol &TerrainConfig::get_symbol(FeatureLighting lighting)
{
    return this->symbols.at(lighting);
}

/*!
 * @brief 指定した照明の表示シンボルを返す
 * @param lighting 照明状態
 */
const DisplaySymbol &TerrainConfig::get_symbol(FeatureLighting lighting) const
{
    return this->symbols.at(lighting);
}

/*!
 * @brief 照明ごとの表示シンボルを置き換える
 * @param next_symbols 新しいシンボル
 */
void TerrainConfig::set_symbols(const std::flat_map<FeatureLighting, DisplaySymbol> &next_symbols)
{
    this->symbols = next_symbols;
}

/*!
 * @brief 指定した照明の表示シンボルを置き換える
 * @param lighting 照明状態
 * @param display_symbol 新しいシンボル
 */
void TerrainConfig::set_symbol(FeatureLighting lighting, const DisplaySymbol &display_symbol)
{
    this->symbols.at(lighting) = display_symbol;
}
