/*!
 * @file terrain-config.h
 * @brief プレイヤーが変えた地形の表示シンボル
 */

#pragma once

#include "system/terrain/terrain-definition.h"

class TerrainConfig {
public:
    TerrainConfig() = default;
    explicit TerrainConfig(const TerrainSymbols &symbols);
    TerrainConfig(const TerrainConfig &) = delete;
    TerrainConfig &operator=(const TerrainConfig &) = delete;
    TerrainConfig(TerrainConfig &&) = default;
    TerrainConfig &operator=(TerrainConfig &&) = delete;

    TerrainSymbols &get_symbols();
    const TerrainSymbols &get_symbols() const;
    DisplaySymbol &get_symbol(int lighting);
    const DisplaySymbol &get_symbol(int lighting) const;
    void set_symbols(const TerrainSymbols &next_symbols);
    void set_symbol(int lighting, const DisplaySymbol &display_symbol);

private:
    TerrainSymbols symbols{};
};
