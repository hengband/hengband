/*!
 * @file dungeon-definition.cpp
 * @brief ダンジョン定義の実装
 */

#include "system/dungeon/dungeon-definition.h"
#include "dungeon/dungeon-flag-mask.h"
#include "floor/floor-base-definitions.h"
#include "grid/grid.h"
#include "room/door-definition.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/enums/terrain/terrain-conversion-type.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-service.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "term/z-rand.h"
#include <algorithm>
#include <fmt/format.h>

bool DungeonDefinition::has_river_flag() const
{
    return this->flags.has_any_of(DF_RIVER_MASK);
}

bool DungeonDefinition::has_guardian() const
{
    return this->final_guardian != MonraceId::PLAYER;
}

const MonraceDefinition &DungeonDefinition::get_guardian() const
{
    const auto &monraces = MonraceList::get_instance();
    return monraces.get_monrace(this->final_guardian);
}

/*
 * @brief 地形とそれへのアクションから新しい地形IDを返す
 * @param terrain_id 元の地形ID
 * @param action 地形特性
 * @return 新しい地形ID
 */
short DungeonDefinition::convert_terrain_id(short terrain_id, TerrainCharacteristics action) const
{
    const auto &terrain = TerrainList::get_instance().get_terrain(terrain_id);
    for (auto i = 0; i < MAX_FEAT_STATES; i++) {
        if (terrain.state[i].action == action) {
            return this->convert_terrain_id(terrain.state[i].result);
        }
    }

    if (terrain.flags.has(TerrainCharacteristics::PERMANENT)) {
        return terrain_id;
    }

    const auto has_action_flag = TerrainDefinition::has(action, TerrainAction::DESTROY);
    return has_action_flag ? this->convert_terrain_id(terrain.destroyed) : terrain_id;
}

short DungeonDefinition::convert_terrain_id(short terrain_id) const
{
    const auto &terrain = TerrainList::get_instance().get_terrain(terrain_id);
    if (terrain.flags.has_not(TerrainCharacteristics::CONVERT)) {
        return terrain_id;
    }

    switch (terrain.conversion_type) {
    case TerrainConversionType::FLOOR:
        return this->select_floor_terrain_id();
    case TerrainConversionType::WALL:
        return this->select_wall_terrain_id();
    case TerrainConversionType::INNER:
        return this->inner_wall;
    case TerrainConversionType::OUTER:
        return this->outer_wall;
    case TerrainConversionType::SOLID:
        return this->outer_wall;
    case TerrainConversionType::STREAM:
        return this->select_stream_terrain_id(terrain_id, terrain.stream_index);
    default:
        return terrain_id;
    }
}

void DungeonDefinition::sort_streams_by_priority()
{
    std::stable_sort(this->streams.begin(), this->streams.end(), [](const auto &lhs, const auto &rhs) {
        return lhs.priority < rhs.priority;
    });
}

short DungeonDefinition::select_stream_terrain_id(short terrain_id, int stream_index) const
{
    if ((stream_index < 0) || (static_cast<size_t>(stream_index) >= this->streams.size())) {
        return terrain_id;
    }

    const auto stream_terrain_id = this->streams[stream_index].terrain_id;
    return stream_terrain_id > 0 ? stream_terrain_id : terrain_id;
}

/*!
 * @brief ドアやカーテンが開いているかを調べる
 * @param terrain_id 地形情報のID
 * @return 開いているか否か
 * @details 上流で地形側の判定と併せて判定すること
 */
bool DungeonDefinition::is_open(short terrain_id) const
{
    return terrain_id != this->convert_terrain_id(terrain_id, TerrainCharacteristics::CLOSE);
}

/*!
 * @brief ダンジョンを制覇したかを返す
 * @return そもそもダンジョンの主がいなかったらfalse、主がいるならば主を撃破したか否か
 */
bool DungeonDefinition::is_conquered() const
{
    if (!this->has_guardian()) {
        return false;
    }

    return MonraceService::is_dead_unique(this->final_guardian);
}

std::string DungeonDefinition::build_entrance_message() const
{
    constexpr auto fmt = _("ここには{}の入り口({}階相当)があります", "There is the entrance of {} (Danger level: {})");
    return fmt::format(fmt, this->name, this->mindepth);
}

std::string DungeonDefinition::describe_depth() const
{
    return fmt::format(_("{}({}階相当)", "{}(level {})"), this->text, this->mindepth);
}

/*
 * @brief 洞窟らしい地形 (湖、溶岩、瓦礫、森林)の個数を決める
 * @return 地形の個数
 */
int DungeonDefinition::calc_cavern_terrains() const
{
    auto count = 0;
    if (this->flags.has(DungeonFeatureType::LAKE_WATER)) {
        count += 3;
    }

    if (this->flags.has(DungeonFeatureType::LAKE_LAVA)) {
        count += 3;
    }

    if (this->flags.has(DungeonFeatureType::LAKE_RUBBLE)) {
        count += 3;
    }

    if (this->flags.has(DungeonFeatureType::LAKE_TREE)) {
        count += 3;
    }

    return count;
}

/*!
 * @brief 川地形の種類 (普通の川、溶岩、毒沼、酸沼)を決める
 * @param threshold 川生成の確率閾値 (深いフロアほど生成率が高い)
 * @return 川地形の生成条件が満たされたら地形タグの組み合わせ (深/浅)、満たされなかったらnullopt
 */
tl::optional<std::pair<TerrainTag, TerrainTag>> DungeonDefinition::decide_river_terrains(int threshold) const
{
    if (this->flags.has(DungeonFeatureType::WATER_RIVER) && (randint1(MAX_DEPTH * 2) - 1 > threshold)) {
        return std::make_pair<TerrainTag, TerrainTag>(TerrainTag::DEEP_WATER, TerrainTag::SHALLOW_WATER);
    }

    std::vector<std::pair<TerrainTag, TerrainTag>> tags;
    if (this->flags.has(DungeonFeatureType::LAVA_RIVER)) {
        tags.emplace_back(TerrainTag::DEEP_LAVA, TerrainTag::SHALLOW_LAVA);
    }

    if (this->flags.has(DungeonFeatureType::POISONOUS_RIVER)) {
        tags.emplace_back(TerrainTag::DEEP_POISONOUS_PUDDLE, TerrainTag::SHALLOW_POISONOUS_PUDDLE);
    }

    if (this->flags.has(DungeonFeatureType::ACID_RIVER)) {
        tags.emplace_back(TerrainTag::DEEP_ACID_PUDDLE, TerrainTag::SHALLOW_ACID_PUDDLE);
    }

    if (tags.empty()) {
        return tl::nullopt;
    }

    return rand_choice(tags);
}

DoorKind DungeonDefinition::select_door_kind() const
{
    const auto possibility = this->flags.has(DungeonFeatureType::NO_CAVE) ? 16 : 256;
    if (this->flags.has(DungeonFeatureType::CURTAIN) && one_in_(possibility)) {
        return DoorKind::CURTAIN;
    }

    if (this->flags.has(DungeonFeatureType::GLASS_DOOR)) {
        return DoorKind::GLASS_DOOR;
    }

    return DoorKind::DOOR;
}

short DungeonDefinition::select_floor_terrain_id() const
{
    return this->prob_table_floor.pick_one_at_random();
}

short DungeonDefinition::select_wall_terrain_id() const
{
    return this->prob_table_wall.pick_one_at_random();
}

void DungeonDefinition::set_guardian_flag()
{
    if (this->has_guardian()) {
        auto &monrace = this->get_guardian();
        monrace.misc_flags.set(MonsterMiscType::GUARDIAN);
    }
}

/*!
 * @brief 最小面積が保証されるダンジョンにはVAULTを生成しないフラグをセットする.
 */
void DungeonDefinition::set_no_vault_flag_if_smallest()
{
    if (this->flags.has(DungeonFeatureType::SMALLEST)) {
        this->flags.set(DungeonFeatureType::NO_VAULT);
    }
}

MonraceDefinition &DungeonDefinition::get_guardian()
{
    return MonraceList::get_instance().get_monrace(this->final_guardian);
}

const Pos2D &DungeonDefinition::get_position() const
{
    return this->pos;
}

void DungeonDefinition::initialize_position(const Pos2D &pos_tokens)
{
    this->pos = pos_tokens;
}
