/*!
 * @file terrain-configs.cpp
 * @brief プレイヤーが変えた地形の表示シンボル一覧
 */

#include "system/terrain/terrain-configs.h"
#include "system/angband-exceptions.h"
#include "system/terrain/terrain-config.h"
#include "system/terrain/terrain-list.h"
#include <fmt/format.h>

TerrainConfigs TerrainConfigs::instance{};

TerrainConfigs::~TerrainConfigs() = default;

/*!
 * @brief 唯一の一覧を返す
 */
TerrainConfigs &TerrainConfigs::get_instance()
{
    return instance;
}

/*!
 * @brief 定義のシンボルで一覧を作り直す
 */
void TerrainConfigs::initialize()
{
    this->reset_from_definitions();
}

/*!
 * @brief 地形IDの設定枠が無ければ、空のシンボルで足す
 * @param terrain_id 地形ID
 */
void TerrainConfigs::ensure(short terrain_id)
{
    if (terrain_id < 0) {
        THROW_EXCEPTION(std::runtime_error, fmt::format("Invalid terrain ID: {}", terrain_id));
    }

    const auto index = static_cast<size_t>(terrain_id);
    while (this->configs.size() <= index) {
        this->configs.emplace_back(make_terrain_symbols());
    }
}

/*!
 * @brief 地形IDの表示設定を返す
 * @param terrain_id 地形ID
 */
const TerrainConfig &TerrainConfigs::get_config(short terrain_id) const
{
    this->validate(terrain_id);
    return this->configs.at(static_cast<size_t>(terrain_id));
}

/*!
 * @brief 地形IDの表示設定を返す
 * @param terrain_id 地形ID
 * @details テストが定義のあとに地形を足すので、枠が無ければ空のシンボルで足す。
 */
TerrainConfig &TerrainConfigs::get_config(short terrain_id)
{
    this->ensure(terrain_id);
    return this->configs[static_cast<size_t>(terrain_id)];
}

/*!
 * @brief 地形IDの表示シンボルを返す
 * @param terrain_id 地形ID
 */
const std::flat_map<FeatureLighting, DisplaySymbol> &TerrainConfigs::get_symbols(short terrain_id) const
{
    return this->get_config(terrain_id).get_symbols();
}

/*!
 * @brief 地形IDの表示シンボルを返す
 * @param terrain_id 地形ID
 * @details テストが定義のあとに地形を足すので、枠が無ければ空のシンボルで足す。
 */
std::flat_map<FeatureLighting, DisplaySymbol> &TerrainConfigs::get_symbols(short terrain_id)
{
    return this->get_config(terrain_id).get_symbols();
}

/*!
 * @brief 表示設定を定義のシンボルへ戻す
 * @details 定義 JSON の欠番は idx が 0 のまま残る。idx へ書くと、未知の地形の設定が空の文字で上書きされる。
 */
void TerrainConfigs::reset_from_definitions()
{
    const auto &terrains = TerrainList::get_instance();
    this->configs.clear();
    for (size_t index = 0; index < terrains.size(); ++index) {
        const auto &terrain = terrains.get_terrain(static_cast<short>(index));
        this->configs.emplace_back(terrain.symbol_definitions);
    }
}

void TerrainConfigs::validate(short terrain_id) const
{
    if ((terrain_id < 0) || (static_cast<size_t>(terrain_id) >= this->configs.size())) {
        THROW_EXCEPTION(std::runtime_error, fmt::format("Invalid terrain ID: {}", terrain_id));
    }
}
