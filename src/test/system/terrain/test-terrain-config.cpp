/*!
 * @file test-terrain-config.cpp
 * @brief プレイヤーが変えた地形の表示シンボルのテスト
 *
 * 照明ごとのシンボルが別々に変わること、地形ごとに別のシンボルを持てること、
 * 表示の初期化で定義のシンボルに戻ることを検証する。
 */

#include "system/terrain/terrain-config.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-list.h"
#include "util/finalizer.h"
#include "view/display-symbol.h"

#include <doctest/doctest.h>

#include <vector>

TEST_CASE("TerrainConfig updates one lighting level without changing the others")
{
    const TerrainSymbols defined{ { DisplaySymbol{ 1, '.' }, DisplaySymbol{ 2, '.' }, DisplaySymbol{ 3, '.' } } };
    TerrainConfig config{ defined };

    config.set_symbol(F_LIT_DARK, { 8, '#' });

    CHECK_EQ(config.get_symbol(F_LIT_STANDARD), DisplaySymbol{ 1, '.' });
    CHECK_EQ(config.get_symbol(F_LIT_LITE), DisplaySymbol{ 2, '.' });
    CHECK_EQ(config.get_symbol(F_LIT_DARK), DisplaySymbol{ 8, '#' });

    const TerrainSymbols symbols{ { DisplaySymbol{ 4, '~' }, DisplaySymbol{ 5, '~' }, DisplaySymbol{ 6, '~' } } };
    config.set_symbols(symbols);
    CHECK_EQ(config.get_symbols(), symbols);
}

TEST_CASE("TerrainConfigs keeps symbols for each terrain")
{
    auto &configs = TerrainConfigs::get_instance();
    constexpr short floor_id = 1;
    constexpr short wall_id = 2;
    const auto saved_floor = configs.get_symbols(floor_id);
    const auto saved_wall = configs.get_symbols(wall_id);
    const auto restore = util::make_finalizer([&configs, saved_floor, saved_wall] {
        configs.get_symbols(floor_id) = saved_floor;
        configs.get_symbols(wall_id) = saved_wall;
    });

    configs.get_symbols(floor_id)[F_LIT_STANDARD] = { 1, '.' };
    configs.get_symbols(wall_id)[F_LIT_STANDARD] = { 7, '#' };

    CHECK_EQ(configs.get_symbols(floor_id)[F_LIT_STANDARD], DisplaySymbol{ 1, '.' });
    CHECK_EQ(configs.get_symbols(wall_id)[F_LIT_STANDARD], DisplaySymbol{ 7, '#' });
}

TEST_CASE("TerrainConfigs::reset_from_definitions() copies the defined symbols")
{
    auto &configs = TerrainConfigs::get_instance();
    std::vector<TerrainSymbols> saved_symbols;
    saved_symbols.reserve(configs.size());
    for (const auto &config : configs) {
        saved_symbols.push_back(config.get_symbols());
    }
    auto &terrains = TerrainList::get_instance();
    const auto old_size = terrains.size();
    const auto restore = util::make_finalizer([&configs, &terrains, saved_symbols, old_size] {
        for (int i = 0; i < static_cast<int>(saved_symbols.size()); ++i) {
            configs.get_symbols(static_cast<short>(i)) = saved_symbols[i];
        }
        terrains.resize(old_size);
    });

    terrains.resize(old_size + 1);
    const auto terrain_id = static_cast<short>(old_size);
    auto &terrain = terrains.get_terrain(terrain_id);
    terrain.idx = terrain_id;
    terrain.symbol_definitions = { DisplaySymbol{ 3, '#' }, DisplaySymbol{ 4, '#' }, DisplaySymbol{ 5, '#' } };
    configs.get_symbols(terrain_id) = { DisplaySymbol{ 9, '+' }, DisplaySymbol{ 9, '+' }, DisplaySymbol{ 9, '+' } };

    configs.reset_from_definitions();

    CHECK_EQ(configs.get_symbols(terrain_id), terrain.symbol_definitions);
}
