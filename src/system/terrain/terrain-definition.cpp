/*!
 * @file terrain-definition.cpp
 * @brief 地形定義 (TerrainDefinition) の実装
 */

#include "system/terrain/terrain-definition.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/enums/terrain/terrain-tag.h"
#include "util/flag-group.h"
#include <algorithm>
#include <unordered_map>

namespace {
const std::unordered_map<TerrainCharacteristics, EnumClassFlagGroup<TerrainAction>> TERRAIN_ACTIONS_TABLE = {
    { TerrainCharacteristics::BASH, { TerrainAction::CRASH_GLASS } },
    { TerrainCharacteristics::DISARM, { TerrainAction::DESTROY } },
    { TerrainCharacteristics::TUNNEL, { TerrainAction::DESTROY, TerrainAction::CRASH_GLASS } },
    { TerrainCharacteristics::STONE, { TerrainAction::DESTROY, TerrainAction::CRASH_GLASS } },
    { TerrainCharacteristics::CAN_DISINTEGRATE, { TerrainAction::DESTROY, TerrainAction::NO_DROP, TerrainAction::CRASH_GLASS } },
};
}

bool TerrainDefinition::has(TerrainCharacteristics tc, TerrainAction ta)
{
    static const auto begin = TERRAIN_ACTIONS_TABLE.begin();
    static const auto end = TERRAIN_ACTIONS_TABLE.end();
    const auto action = std::find_if(begin, end, [tc](const auto &x) { return x.first == tc; });
    if (action == end) {
        return false;
    }

    return action->second.has(ta);
}

bool TerrainDefinition::is_permanent_wall() const
{
    return this->flags.has_all_of({ TerrainCharacteristics::WALL, TerrainCharacteristics::PERMANENT });
}

bool TerrainDefinition::can_damage_player() const
{
    return this->flags.has_any_of({
               TerrainCharacteristics::LAVA,
               TerrainCharacteristics::COLD_PUDDLE,
               TerrainCharacteristics::ELEC_PUDDLE,
               TerrainCharacteristics::ACID_PUDDLE,
               TerrainCharacteristics::POISON_PUDDLE,
           }) ||
           this->flags.has_all_of({ TerrainCharacteristics::WATER, TerrainCharacteristics::DEEP });
}

/*!
 * @brief ドアやカーテンが開いているかを調べる
 * @return CLOSE フラグがあるとき真。開いたドアやカーテンである
 * @details ダンジョン側で開閉できるかの判定と併せて使う
 */
bool TerrainDefinition::is_open() const
{
    return this->flags.has(TerrainCharacteristics::CLOSE);
}

/*!
 * @brief 閉じたドアであるかを調べる
 * @return 閉じたドアか否か
 */
bool TerrainDefinition::is_closed_door() const
{
    return (this->flags.has(TerrainCharacteristics::OPEN) || this->flags.has(TerrainCharacteristics::BASH)) &&
           this->flags.has_not(TerrainCharacteristics::MOVE);
}

bool TerrainDefinition::has(TerrainCharacteristics tc) const
{
    return this->flags.has(tc);
}

bool TerrainDefinition::init_trap_type(TrapType type)
{
    if (this->flags.has_not(TerrainCharacteristics::TRAP)) {
        return false;
    }

    this->trap_type = type;
    return true;
}

bool TerrainDefinition::init_pattern_tile_type(PatternTileType type)
{
    if (this->flags.has_not(TerrainCharacteristics::PATTERN)) {
        return false;
    }

    this->pattern_tile_type = type;
    return true;
}

bool TerrainDefinition::init_store_sale_type(StoreSaleType type)
{
    if (this->flags.has_not(TerrainCharacteristics::STORE)) {
        return false;
    }

    this->store_sale_type = type;
    return true;
}

bool TerrainDefinition::init_building_type(BuildingType type)
{
    if (this->flags.has_not(TerrainCharacteristics::BLDG)) {
        return false;
    }

    this->building_type = type;
    return true;
}

bool TerrainDefinition::init_conversion_type(TerrainConversionType type, int index)
{
    if (this->flags.has_not(TerrainCharacteristics::CONVERT)) {
        return false;
    }

    if (type == TerrainConversionType::STREAM) {
        if (index < 0) {
            return false;
        }

        this->stream_index = index;
    }
    this->conversion_type = type;

    return true;
}
