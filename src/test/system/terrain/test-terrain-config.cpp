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
    const std::flat_map<FeatureLighting, DisplaySymbol> defined{
        { FeatureLighting::STANDARD, DisplaySymbol{ 1, '.' } },
        { FeatureLighting::LITE, DisplaySymbol{ 2, '.' } },
        { FeatureLighting::DARK, DisplaySymbol{ 3, '.' } },
    };
    TerrainConfig config{ defined };

    config.set_symbol(FeatureLighting::DARK, { 8, '#' });

    CHECK_EQ(config.get_symbol(FeatureLighting::STANDARD), DisplaySymbol{ 1, '.' });
    CHECK_EQ(config.get_symbol(FeatureLighting::LITE), DisplaySymbol{ 2, '.' });
    CHECK_EQ(config.get_symbol(FeatureLighting::DARK), DisplaySymbol{ 8, '#' });

    const std::flat_map<FeatureLighting, DisplaySymbol> symbols{
        { FeatureLighting::STANDARD, DisplaySymbol{ 4, '~' } },
        { FeatureLighting::LITE, DisplaySymbol{ 5, '~' } },
        { FeatureLighting::DARK, DisplaySymbol{ 6, '~' } },
    };
    config.set_symbols(symbols);
    CHECK_EQ(config.get_symbols(), symbols);
}

TEST_CASE("TerrainConfigs keeps symbols for each terrain")
{
    auto &configs = TerrainConfigs::get_instance();
    const auto saved_count = configs.size();
    std::vector<std::flat_map<FeatureLighting, DisplaySymbol>> saved_symbols;
    saved_symbols.reserve(saved_count);
    for (const auto &config : configs) {
        saved_symbols.push_back(config.get_symbols());
    }
    constexpr short floor_id = 1;
    constexpr short wall_id = 2;
    const auto restore = util::make_finalizer([&configs, saved_count, saved_symbols] {
        configs.resize(saved_count);
        for (size_t i = 0; i < saved_symbols.size(); ++i) {
            configs.get_symbols(static_cast<short>(i)) = saved_symbols[i];
        }
    });

    configs.get_symbols(floor_id).at(FeatureLighting::STANDARD) = { 1, '.' };
    configs.get_symbols(wall_id).at(FeatureLighting::STANDARD) = { 7, '#' };

    CHECK_EQ(configs.get_symbols(floor_id).at(FeatureLighting::STANDARD), DisplaySymbol{ 1, '.' });
    CHECK_EQ(configs.get_symbols(wall_id).at(FeatureLighting::STANDARD), DisplaySymbol{ 7, '#' });
}

TEST_CASE("TerrainConfigs::reset_from_definitions() copies the defined symbols")
{
    auto &configs = TerrainConfigs::get_instance();
    const auto saved_count = configs.size();
    std::vector<std::flat_map<FeatureLighting, DisplaySymbol>> saved_symbols;
    saved_symbols.reserve(saved_count);
    for (const auto &config : configs) {
        saved_symbols.push_back(config.get_symbols());
    }
    auto &terrains = TerrainList::get_instance();
    const auto old_size = terrains.size();
    const auto restore = util::make_finalizer([&configs, &terrains, saved_symbols, saved_count, old_size] {
        terrains.resize(old_size);
        configs.resize(saved_count);
        for (size_t i = 0; i < saved_symbols.size(); ++i) {
            configs.get_symbols(static_cast<short>(i)) = saved_symbols[i];
        }
    });

    terrains.resize(old_size + 1);
    const auto terrain_id = static_cast<short>(old_size);
    auto &terrain = terrains.get_terrain(terrain_id);
    terrain.idx = terrain_id;
    terrain.symbol_definitions = {
        { FeatureLighting::STANDARD, { 3, '#' } },
        { FeatureLighting::LITE, { 4, '#' } },
        { FeatureLighting::DARK, { 5, '#' } },
    };
    configs.get_symbols(terrain_id) = {
        { FeatureLighting::STANDARD, { 9, '+' } },
        { FeatureLighting::LITE, { 9, '+' } },
        { FeatureLighting::DARK, { 9, '+' } },
    };

    configs.reset_from_definitions();

    CHECK_EQ(configs.get_symbols(terrain_id), terrain.symbol_definitions);
}

TEST_CASE("TerrainConfigs::reset_from_definitions() keeps id 0 when a gap idx is 0")
{
    auto &configs = TerrainConfigs::get_instance();
    auto &terrains = TerrainList::get_instance();
    const auto saved_count = configs.size();
    std::vector<std::flat_map<FeatureLighting, DisplaySymbol>> saved_symbols;
    saved_symbols.reserve(saved_count);
    for (const auto &config : configs) {
        saved_symbols.push_back(config.get_symbols());
    }
    const auto old_size = terrains.size();
    const auto had_zero = old_size > 0;
    std::flat_map<FeatureLighting, DisplaySymbol> saved_zero_symbols;
    short saved_zero_idx = 0;
    if (had_zero) {
        const auto &zero = terrains.get_terrain(0);
        saved_zero_symbols = zero.symbol_definitions;
        saved_zero_idx = zero.idx;
    }
    const auto restore = util::make_finalizer([&configs, &terrains, saved_symbols, saved_count, old_size, had_zero, saved_zero_symbols, saved_zero_idx] {
        if (had_zero) {
            auto &zero = terrains.get_terrain(0);
            zero.symbol_definitions = saved_zero_symbols;
            zero.idx = saved_zero_idx;
        }
        terrains.resize(old_size);
        configs.resize(saved_count);
        for (size_t i = 0; i < saved_symbols.size(); ++i) {
            configs.get_symbols(static_cast<short>(i)) = saved_symbols[i];
        }
    });

    if (old_size < 2) {
        terrains.resize(2);
    } else {
        terrains.resize(old_size + 1);
    }
    auto &zero = terrains.get_terrain(0);
    zero.idx = 0;
    zero.symbol_definitions = {
        { FeatureLighting::STANDARD, { 1, ' ' } },
        { FeatureLighting::LITE, { 1, ' ' } },
        { FeatureLighting::DARK, { 1, ' ' } },
    };
    const auto gap_id = static_cast<short>(terrains.size() - 1);
    auto &gap = terrains.get_terrain(gap_id);
    gap.idx = 0;
    gap.symbol_definitions = make_terrain_symbols();

    configs.reset_from_definitions();

    CHECK_EQ(configs.get_symbols(0).at(FeatureLighting::STANDARD), DisplaySymbol{ 1, ' ' });
    CHECK_EQ(configs.get_symbols(gap_id).at(FeatureLighting::STANDARD).character, '\0');
}
