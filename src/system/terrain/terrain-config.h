/*!
 * @file terrain-config.h
 * @brief プレイヤーが変えた地形の表示シンボル
 */

#pragma once

#include "system/terrain/terrain-definition.h"

class TerrainConfig {
public:
    TerrainConfig() = default;
    explicit TerrainConfig(const std::flat_map<FeatureLighting, DisplaySymbol> &symbols);
    TerrainConfig(const TerrainConfig &) = delete;
    TerrainConfig &operator=(const TerrainConfig &) = delete;
    TerrainConfig(TerrainConfig &&) = default;
    TerrainConfig &operator=(TerrainConfig &&) = delete;

    std::flat_map<FeatureLighting, DisplaySymbol> &get_symbols();
    const std::flat_map<FeatureLighting, DisplaySymbol> &get_symbols() const;
    DisplaySymbol &get_symbol(FeatureLighting lighting);
    const DisplaySymbol &get_symbol(FeatureLighting lighting) const;
    void set_symbols(const std::flat_map<FeatureLighting, DisplaySymbol> &next_symbols);
    void set_symbol(FeatureLighting lighting, const DisplaySymbol &display_symbol);

private:
    std::flat_map<FeatureLighting, DisplaySymbol> symbols = make_terrain_symbols();
};
