/*!
 * @file floor-info.cpp
 * @brief フロアの地形、モンスター、アイテムを扱う
 */

#include "system/floor/floor-info.h"
#include "dungeon/quest.h"
#include "effect/effect-characteristics.h"
#include "floor/floor-object.h"
#include "floor/geometry.h"
#include "floor/line-of-sight.h"
#include "game-option/birth-options.h"
#include "game-option/game-play-options.h"
#include "locale/language-switcher.h"
#include "monster/monster-timed-effects.h"
#include "object-enchant/item-apply-magic.h"
#include "system/angband-system.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-service.h"
#include "system/baseitem/baseitem-allocation.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/dungeon/dungeon-list.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/enums/grid-count-kind.h"
#include "system/enums/monrace/monrace-hook-types.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/floor/town-info.h"
#include "system/floor/wilderness-grid.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/services/dungeon-monrace-service.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "target/projection-path-calculator.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-range.h"
#include "util/finalizer.h"
#include "util/point-2d.h"
#include "world/world.h"
#include <algorithm>
#include <array>
#include <fmt/format.h>
#include <ranges>

namespace {
//!< @brief 最小面積ダンジョン(迷宮/金鉱)の大きさを「1ブロック×1ブロック」と定義した時の、1フロアのブロック数
constexpr std::array<std::pair<int, int>, 9> dungeon_blocks{
    {
        { 1, 1 },
        { 1, 2 },
        { 1, 3 },
        { 2, 1 },
        { 2, 2 },
        { 2, 3 },
        { 3, 1 },
        { 3, 2 },
        { 3, 3 },
    }
};

constexpr auto MIN_AREA_BLOCKS = 1; //!< 最小面積ダンジョンのブロック数(1ブロック×1ブロック)
constexpr auto MEDIUM_AREA_BLOCKS = 4; //!< 中面積ダンジョンのブロック数(2ブロック×2ブロック)
constexpr auto MAX_AREA_BLOCKS = 9; //!< 最大面積ダンジョンのブロック数(3ブロック×3ブロック)
}

FloorType::FloorType()
    : grid_array(MAX_HGT, std::vector<Grid>(MAX_WID))
    , o_list(MAX_FLOOR_ITEMS)
    , m_list(MAX_FLOOR_MONSTERS)
    , quest_number(QuestId::NONE)
{
    std::ranges::generate(this->o_list, [] { return std::make_shared<ItemEntity>(); });
}

int FloorType::get_level() const
{
    return this->dun_level;
}

Grid &FloorType::get_grid(const Pos2D &pos)
{
    return this->grid_array[pos.y][pos.x];
}

const Grid &FloorType::get_grid(const Pos2D &pos) const
{
    return this->grid_array[pos.y][pos.x];
}

Rect2D FloorType::get_area(FloorBoundary fb) const
{
    switch (fb) {
    case FloorBoundary::OUTER_WALL_EXCLUSIVE:
        return Rect2D(1, 1, this->height - 2, this->width - 2);
    case FloorBoundary::OUTER_WALL_INCLUSIVE:
        return Rect2D(0, 0, this->height - 1, this->width - 1);
    default:
        THROW_EXCEPTION(std::logic_error, fmt::format("Invalid FloorBoundary is specified!: {}", enum2i(fb)));
    }
}

bool FloorType::is_entering_dungeon() const
{
    return this->entering_dungeon;
}

bool FloorType::is_leaving_dungeon() const
{
    return this->leaving_dungeon;
}

bool FloorType::is_underground() const
{
    return this->dun_level > 0;
}

bool FloorType::is_in_quest() const
{
    return this->quest_number != QuestId::NONE;
}

void FloorType::set_dungeon_index(DungeonId id)
{
    this->dungeon_id = id;
}

void FloorType::reset_dungeon_index()
{
    this->set_dungeon_index(DungeonId::WILDERNESS);
}

const DungeonDefinition &FloorType::get_dungeon_definition() const
{
    return DungeonList::get_instance().get_dungeon(this->dungeon_id);
}

/*!
 * @brief 新しく入ったダンジョンの階層に固定されているランダムクエストを探し出しIDを返す。
 * @param level 検索対象になる階
 * @return クエストIDを返す。該当がない場合0を返す。
 */
QuestId FloorType::get_random_quest_id(tl::optional<int> level_opt) const
{
    if (this->dungeon_id != DungeonId::ANGBAND) {
        return QuestId::NONE;
    }

    const auto level = level_opt.value_or(this->dun_level);
    const auto &quests = QuestList::get_instance();
    for (auto quest_id : RANDOM_QUEST_ID_RANGE) {
        const auto &quest = quests.get_quest(quest_id);
        auto is_random_quest = (quest.type == QuestKindType::RANDOM);
        is_random_quest &= (quest.status == QuestStatusType::TAKEN);
        is_random_quest &= (quest.level == level);
        is_random_quest &= (quest.dungeon == DungeonId::ANGBAND);
        if (is_random_quest) {
            return quest_id;
        }
    }

    return QuestId::NONE;
}

/*!
 * @brief 新しく入ったダンジョンの階層に固定されている一般のクエストを探し出しIDを返す.
 * @param bonus 検索対象になる階へのボーナス。通常0
 * @return クエストIDを返す。該当がない場合0を返す。
 */
QuestId FloorType::get_quest_id(int bonus) const
{
    const auto &quests = QuestList::get_instance();
    if (this->is_in_quest()) {
        return this->quest_number;
    }

    const auto level = this->dun_level + bonus;
    for (const auto &[quest_id, quest] : quests) {
        if (quest.status != QuestStatusType::TAKEN) {
            continue;
        }

        auto depth_quest = (quest.type == QuestKindType::KILL_LEVEL);
        depth_quest &= !(quest.flags & QUEST_FLAG_PRESET);
        depth_quest &= (quest.level == level);
        depth_quest &= (quest.dungeon == this->dungeon_id);
        if (depth_quest) {
            return quest_id;
        }
    }

    return this->get_random_quest_id(level);
}

/*
 * @brief 与えられた座標のグリッドがLOSフラグを持つかを調べる
 * @param pos 座標
 * @return LOSフラグを持つか否か
 */
bool FloorType::has_los_at(const Pos2D &pos) const
{
    return this->get_grid(pos).has_los();
}

bool FloorType::has_los_terrain_at(const Pos2D &pos) const
{
    return this->get_grid(pos).has_los_terrain();
}

bool FloorType::has_terrain_characteristics(const Pos2D &pos, TerrainCharacteristics tc) const
{
    return this->get_grid(pos).has(tc);
}

/*!
 * @brief 特別なフロアにいるかを判定する
 * @return 固定クエスト、アリーナ、モンスター闘技場のいずれかならばtrue
 */
bool FloorType::is_special() const
{
    auto is_in_fixed_quest = this->is_in_quest();
    is_in_fixed_quest &= !inside_quest(this->get_random_quest_id());
    return is_in_fixed_quest || this->inside_arena || AngbandSystem::get_instance().is_phase_out();
}

/*!
 * @brief テレポート・レベル無効フロアの判定
 * @param to_player プレイヤーを対象としているか否か
 * @return テレポート・レベルが不可能ならばtrue
 */
bool FloorType::can_teleport_level(bool to_player) const
{
    auto is_invalid_floor = to_player;
    is_invalid_floor &= inside_quest(this->get_quest_id()) || (this->dun_level >= this->get_dungeon_definition().maxdepth);
    is_invalid_floor &= this->dun_level >= 1;
    is_invalid_floor &= ironman_downward;
    return this->is_special() || is_invalid_floor;
}

bool FloorType::has_marked_grid_at(const Pos2D &pos) const
{
    return this->get_grid(pos).is_mark();
}

bool FloorType::has_closed_door_at(const Pos2D &pos, bool is_mimic) const
{
    return this->get_grid(pos).is_closed_door(is_mimic);
}

bool FloorType::has_trap_at(const Pos2D &pos) const
{
    return this->get_grid(pos).has(TerrainCharacteristics::TRAP);
}

/*!
 * @brief 指定した座標とその周り 8 マス (計 9 マス) に、光る地形があるかを返す
 * @param pos 調べる座標
 * @return 9 マスのどれかの地形 (ミミックを含む) が GLOW を持てば true
 */
bool FloorType::has_glowing_neighbor(const Pos2D &pos) const
{
    return std::ranges::any_of(Direction::directions(), [&](const auto &d) {
        const auto pos_neighbor = pos + d.vec();
        if (!this->contains(pos_neighbor, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
            return false;
        }

        return this->get_grid(pos_neighbor).get_terrain(TerrainKind::MIMIC).flags.has(TerrainCharacteristics::GLOW);
    });
}

/*!
 * @brief 中心からの距離が指定した値以内の座標を返す
 * @param center 中心の座標
 * @param distance 距離 (Grid::calc_distance() で測る)
 * @return 外周の壁を除いたフロアの中で、中心からの距離が distance 以内の座標 (上の行から、行の中は左から順)
 */
std::vector<Pos2D> FloorType::get_positions_within_distance(const Pos2D &center, int distance) const
{
    const auto is_within = [&](const Pos2D &pos) {
        return this->contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE) && Grid::calc_distance(center, pos) <= distance;
    };

    return Rect2D(center, Pos2DVec(distance, distance)) |
           std::views::filter(is_within) |
           std::ranges::to<std::vector<Pos2D>>();
}

/*!
 * @brief 明るさを消した範囲の、地形による明るさ (CAVE_GLOW) を付け直す
 * @param area 付け直す範囲
 * @details 鏡のマスは常に明るくする。暗いダンジョン (DARKNESS) でなければ、そのマスとその周り 8 マスのどれかに光る地形があるマスも明るくする。
 */
void FloorType::relight_area(std::span<const Pos2D> area)
{
    const auto is_dark_dungeon = this->get_dungeon_definition().flags.has(DungeonFeatureType::DARKNESS);
    for (const auto &pos : area) {
        auto &grid = this->get_grid(pos);
        if (grid.is_mirror() || (!is_dark_dungeon && this->has_glowing_neighbor(pos))) {
            grid.info |= CAVE_GLOW;
        }
    }
}

/*!
 * @brief プレイヤーの周辺9マスに該当する地形がいくつあるかを返す
 * @param p_pos プレイヤーの現在位置
 * @param gck 判定条件
 * @param under TRUEならばプレイヤーの直下の座標も走査対象にする
 * @return 該当する地形の数と、該当する地形の中から1つの方向
 */
std::pair<int, Direction> FloorType::count_doors_traps(const Pos2D &p_pos, GridCountKind gck, bool under) const
{
    auto count = 0;
    auto dir = Direction::none();
    for (const auto &d : under ? Direction::directions() : Direction::directions_8()) {
        const auto pos_neighbor = p_pos + d.vec();
        if (!this->has_marked_grid_at(pos_neighbor)) {
            continue;
        }

        if (!this->check_terrain_state(pos_neighbor, gck)) {
            continue;
        }

        ++count;
        dir = d;
    }

    return { count, dir };
}

bool FloorType::check_terrain_state(const Pos2D &pos, GridCountKind gck) const
{
    const auto &grid = this->get_grid(pos);
    switch (gck) {
    case GridCountKind::OPEN: {
        const auto is_open_grid = grid.is_open();
        const auto is_open_dungeon = this->get_dungeon_definition().is_open(grid.get_terrain_id(TerrainKind::MIMIC));
        return is_open_grid && is_open_dungeon;
    }
    case GridCountKind::CLOSED_DOOR:
        return grid.is_closed_door(true);
    case GridCountKind::TRAP:
        return grid.has(TerrainCharacteristics::TRAP);
    default:
        THROW_EXCEPTION(std::logic_error, fmt::format("Invalid GridCountKind is Specified! {}", enum2i(gck)));
    }
}

/*!
 * @brief 魔法の笛でペットを呼び寄せる順番を決める
 * @param index1 フロア内のモンスターインデックス1
 * @param index2 フロア内のモンスターインデックス2
 * @return index1の優先度が高いならtrue、低いならfalse
 */
bool FloorType::order_pet_whistle(short index1, short index2) const
{
    const auto &monster1 = this->m_list[index1];
    const auto &monster2 = this->m_list[index2];
    const auto is_ordered = monster1.order_pet_whistle(monster2);
    if (is_ordered) {
        return *is_ordered;
    }

    return index1 < index2;
}

/*!
 * @brief ペットを開放する順番を決める
 * @param index1 フロア内のモンスターインデックス1
 * @param index2 フロア内のモンスターインデックス2
 * @return index1の優先度が高いならtrue、低いならfalse
 */
bool FloorType::order_pet_dismission(short index1, short index2, short riding_index) const
{
    const auto &monster1 = this->m_list.at(index1);
    const auto &monster2 = this->m_list.at(index2);
    if (index1 == riding_index) {
        return true;
    }

    if (index2 == riding_index) {
        return false;
    }

    const auto is_ordered = monster1.order_pet_dismission(monster2);
    if (is_ordered) {
        return *is_ordered;
    }

    return index1 < index2;
}

bool FloorType::contains(const Pos2D &pos, FloorBoundary fb) const
{
    switch (fb) {
    case FloorBoundary::OUTER_WALL_EXCLUSIVE:
        return (pos.y > 0) && (pos.x > 0) && (pos.y < this->height - 1) && (pos.x < this->width - 1);
    case FloorBoundary::OUTER_WALL_INCLUSIVE:
        return (pos.y >= 0) && (pos.x >= 0) && (pos.y < this->height) && (pos.x < this->width);
    default:
        THROW_EXCEPTION(std::logic_error, fmt::format("Invalid LocationDecision is specified! {}", enum2i(fb)));
    }
}

bool FloorType::is_empty_at(const Pos2D &pos) const
{
    return this->get_grid(pos).is_empty();
}

bool FloorType::can_generate_monster_at(const Pos2D &pos) const
{
    return this->get_grid(pos).can_generate_monster();
}

bool FloorType::can_block_disintegration_at(const Pos2D &pos) const
{
    return this->get_grid(pos).can_block_disintegration();
}

bool FloorType::can_drop_item_at(const Pos2D &pos) const
{
    return this->get_grid(pos).can_drop_item();
}

/*!
 * @brief 指定された座標のマスが現在照らされているかを調べる.
 * @param p_pos プレイヤーの現在位置
 * @param pos 指定座標
 * @return 指定された座標に照明がかかっているならTRUEを返す.
 */
bool FloorType::is_illuminated_at(const Pos2D &p_pos, const Pos2D &pos) const
{
    const auto yy = (pos.y < p_pos.y) ? (pos.y + 1) : (pos.y > p_pos.y) ? (pos.y - 1)
                                                                        : pos.y;
    const auto xx = (pos.x < p_pos.x) ? (pos.x + 1) : (pos.x > p_pos.x) ? (pos.x - 1)
                                                                        : pos.x;
    const auto &grid_yyxx = this->get_grid({ yy, xx });
    const auto &grid_yxx = this->get_grid({ pos.y, xx });
    const auto &grid_yyx = this->get_grid({ yy, pos.x });
    auto is_illuminated = grid_yyxx.has_los_terrain(TerrainKind::MIMIC) && any_bits(grid_yyxx.info, CAVE_GLOW);
    is_illuminated |= grid_yxx.has_los_terrain(TerrainKind::MIMIC) && any_bits(grid_yxx.info, CAVE_GLOW);
    is_illuminated |= grid_yyx.has_los_terrain(TerrainKind::MIMIC) && any_bits(grid_yyx.info, CAVE_GLOW);
    return is_illuminated;
}

/*!
 * @brief 特定の財宝を生成する。指定がない場合、生成階に応じたランダムな財宝を生成する。
 * @param bi_key 財宝を固定生成する場合のBaseitemKey
 * @return 財宝データで初期化したアイテム
 * @details 生成レベルが0になったら1に補正する
 */
ItemEntity FloorType::make_gold(tl::optional<BaseitemKey> bi_key) const
{
    ItemEntity item;
    if (bi_key) {
        item = ItemEntity(*bi_key);
    } else {
        const auto level = this->object_level <= 0 ? 1 : this->object_level;
        item = ItemEntity(this->select_baseitem_id(level, AM_GOLD));
    }

    const auto base = item.get_baseitem_cost();
    item.pval = 3 * base + randint1(6 * base);
    return item;
}

/*!
 * @brief INSTA_ART型の固定アーティファクトの生成を確率に応じて試行する
 * @return 生成したアイテム (失敗したらnullopt)
 * @details 地上生成は禁止、個々のアーティファクト生成条件及び生成確率を潜り抜けなければ生成失敗とする
 * 最初に潜り抜けたINSTA_ART型の固定アーティファクトを生成し、以後はチェックせずスキップする
 */
tl::optional<ItemEntity> FloorType::try_make_instant_artifact() const
{
    if (!this->is_underground()) {
        return tl::nullopt;
    }

    return ArtifactService::try_make_instant_artifact(this->object_level);
}

/*!
 * @brief アイテム生成テーブルからベースアイテムIDを取得する
 * @param level_initial 生成基準階層 (天界や地獄の階層もそのまま渡ってくる)
 * @param mode 生成モード
 * @return 選ばれたベースアイテムID
 */
short FloorType::select_baseitem_id(int level_initial, uint32_t mode) const
{
    auto level = level_initial;
    if (level > MAX_DEPTH - 1) {
        level = MAX_DEPTH - 1;
    }

    if ((level > 0) && this->get_dungeon_definition().flags.has_not(DungeonFeatureType::BEGINNER)) {
        if (one_in_(CHANCE_BASEITEM_LEVEL_BOOST)) {
            level = 1 + (level * MAX_DEPTH / randint1(MAX_DEPTH));
        }
    }

    const auto &table = BaseitemAllocationTable::get_instance();
    return table.draw_lottery(level, mode, decide_selection_count());
}

bool FloorType::filter_monrace_terrain(MonraceId monrace_id, MonraceHookTerrain hook) const
{
    const auto is_suitable_for_dungeon = !this->is_underground() || DungeonMonraceService::is_suitable_for_dungeon(this->dungeon_id, monrace_id);
    const auto &monraces = MonraceList::get_instance();
    const auto &monrace = monraces.get_monrace(monrace_id);
    switch (hook) {
    case MonraceHookTerrain::NONE:
        return true;
    case MonraceHookTerrain::FLOOR:
        return monrace.is_suitable_for_floor();
    case MonraceHookTerrain::SHALLOW_WATER:
        return is_suitable_for_dungeon && monrace.is_suitable_for_shallow_water();
    case MonraceHookTerrain::DEEP_WATER:
        return is_suitable_for_dungeon && monrace.is_suitable_for_deep_water();
    case MonraceHookTerrain::TRAPPED_PIT:
        return is_suitable_for_dungeon && monrace.is_suitable_for_special_room() && monrace.is_suitable_for_trapped_pit();
    case MonraceHookTerrain::LAVA:
        return is_suitable_for_dungeon && monrace.is_suitable_for_lava();
    default:
        THROW_EXCEPTION(std::logic_error, fmt::format("Invalid monrace hook type is specified! {}", enum2i(hook)));
    }
}

/*!
 * @brief 基本トラップをランダムに選択する
 * @return 選択したトラップのタグ (トラップドアでないならばそのタグ)
 * @details トラップドアは、アリーナ・クエスト・ダンジョンの最下層には設置しない.
 */
TerrainTag FloorType::select_random_trap() const
{
    const auto &terrains = TerrainList::get_instance();
    while (true) {
        const auto tag = terrains.select_normal_trap();
        if (terrains.get_terrain(tag).flags.has_not(TerrainCharacteristics::DOWN_STAIRS)) {
            return tag;
        }

        if (this->inside_arena || inside_quest(this->get_quest_id())) {
            continue;
        }

        if (this->dun_level >= this->get_dungeon_definition().maxdepth) {
            continue;
        }

        return tag;
    }
}

MonraceHook FloorType::get_monrace_hook() const
{
    if (this->is_underground()) {
        return MonraceHook::DUNGEON;
    }

    return WildernessGrids::get_instance().get_monrace_hook();
}

/*!
 * @brief 指定された広域マップ座標の地勢を元にモンスターの生成条件関数を返す
 * @return 地勢にあったモンスターの生成条件関数
 */
MonraceHookTerrain FloorType::get_monrace_hook_terrain_at(const Pos2D &pos) const
{
    const auto &terrain = this->get_grid(pos).get_terrain();
    if (terrain.flags.has(TerrainCharacteristics::WATER)) {
        return terrain.flags.has(TerrainCharacteristics::DEEP) ? MonraceHookTerrain::DEEP_WATER : MonraceHookTerrain::SHALLOW_WATER;
    }

    if (terrain.flags.has(TerrainCharacteristics::LAVA)) {
        return MonraceHookTerrain::LAVA;
    }

    return MonraceHookTerrain::FLOOR;
}

void FloorType::enter_dungeon(bool state)
{
    this->entering_dungeon = state;
}

void FloorType::leave_dungeon(bool state)
{
    this->leaving_dungeon = state;
}

/*!
 * @brief 指定した時限効果の残りターンが正であるモンスターの番号を返す
 * @param mte 時限効果
 * @return 生きているモンスターの番号。番号の昇順。0番は含まない
 * @details 無効な種族は含めない。残りターンが正でない効果は含めない。
 */
std::set<short> FloorType::collect_monster_indices(MonsterTimedEffect mte) const
{
    std::set<short> indices;
    for (short i = 1; i < this->m_max; i++) {
        const auto &monster = this->m_list[i];
        if (!monster.is_valid()) {
            continue;
        }

        if (!monster.has_timed_effect(mte)) {
            continue;
        }

        indices.insert(i);
    }

    return indices;
}

/*!
 * @brief モンスターの時限効果の残りターンを設定する
 * @param m_idx モンスターのフロア内番号
 * @param effect 設定する時限効果
 * @param turns 設定する残りターン。負数は 0、上限を超える値は効果ごとの上限に切り詰める
 * @param energy_need 無敵が切れるときに行動エネルギーを消費するなら true
 * @return 効果が有効な状態と無効な状態が入れ替わったなら true
 * @details 上限は MONSTER_TIMED_EFFECT_MAX_TURNS を使う。energy_need は無敵を無効にするときだけ使う。
 */
bool FloorType::set_monster_timed_effect(short m_idx, MonsterTimedEffect effect, int turns, bool energy_need)
{
    auto &monster = this->m_list[m_idx];
    const auto max_turns = MONSTER_TIMED_EFFECT_MAX_TURNS.at(effect);
    const auto duration = std::clamp(turns, 0, max_turns);
    const auto active = monster.has_timed_effect(effect);
    const auto will_be_active = duration > 0;
    if ((effect == MonsterTimedEffect::INVULNERABILITY) && active && !will_be_active) {
        monster.consume_invulnerability_energy(energy_need);
    }

    monster.set_timed_effect(effect, duration);
    if (active == will_be_active) {
        return false;
    }

    monster.request_timed_effect_redraw(m_idx, effect);
    return true;
}

/*!
 * @brief モンスター配列の空きを探す
 * @return 使われていないモンスターのフロア内インデックス
 */
short FloorType::pop_empty_index_monster()
{
    /* Normal allocation */
    if (this->m_max < MAX_FLOOR_MONSTERS) {
        const auto i = this->m_max;
        this->m_max++;
        this->m_cnt++;
        return i;
    }

    /* Recycle dead monsters */
    for (short i = 1; i < this->m_max; i++) {
        const auto &monster = this->m_list[i];
        if (monster.is_valid()) {
            continue;
        }

        this->m_cnt++;
        return i;
    }

    if (AngbandWorld::get_instance().character_dungeon) {
        THROW_EXCEPTION(std::runtime_error, _("モンスターが多すぎる！", "Too many monsters!"));
    }

    return 0;
}

/*!
 * @brief アイテム配列から空きを取得する
 * @return 使われていないアイテムのフロア内インデックス
 */
short FloorType::pop_empty_index_item()
{
    if (this->o_list.size() < MAX_FLOOR_ITEMS) {
        this->o_list.push_back(std::make_shared<ItemEntity>());
        return static_cast<short>(this->o_list.size() - 1);
    }

    if (AngbandWorld::get_instance().character_dungeon) {
        THROW_EXCEPTION(std::runtime_error, _("アイテムが多すぎる！", "Too many items!"));
    }

    return 0;
}

/*!
 * @brief ターン経過に伴いグリッドの灯りを消去する
 */
void FloorType::forget_lite()
{
    if (this->lite_n == 0) {
        return;
    }

    for (auto i = 0; i < this->lite_n; i++) {
        const auto y = this->lite_y[i];
        const auto x = this->lite_x[i];
        this->grid_array[y][x].info &= ~(CAVE_LITE);
    }

    this->lite_n = 0;
}

/*!
 * @brief ターン経過に伴いプレイヤーの視界を消去する
 */
void FloorType::forget_view()
{
    if (this->view_n == 0) {
        return;
    }

    for (auto i = 0; i < this->view_n; i++) {
        const auto y = this->view_y[i];
        const auto x = this->view_x[i];
        this->grid_array[y][x].info &= ~(CAVE_VIEW);
    }

    this->view_n = 0;
}

/*!
 * @brief ターン経過に伴いモンスターの灯りを消去する
 */
void FloorType::forget_mon_lite()
{
    for (auto i = 0; i < this->mon_lite_n; i++) {
        const auto y = this->mon_lite_y[i];
        const auto x = this->mon_lite_x[i];
        this->grid_array[y][x].info &= ~(CAVE_MNLT | CAVE_MNDK);
    }

    this->mon_lite_n = 0;
}

void FloorType::reset_mon_lite()
{
    for (auto i = 0; i < this->mon_lite_n; i++) {
        const auto y = this->mon_lite_y[i];
        const auto x = this->mon_lite_x[i];
        auto &grid = this->get_grid({ y, x });
        grid.add_info((grid.info & CAVE_MNLT) ? CAVE_TEMP : CAVE_XTRA);
        grid.info &= ~(CAVE_MNLT | CAVE_MNDK);
    }
}

void FloorType::reset_lite_area()
{
    this->lite_n = 0;
    this->mon_lite_n = 0;
    this->redraw_points.clear();
    this->view_n = 0;
}

void FloorType::set_lite_at(const Pos2D &pos)
{
    if (!this->contains(pos, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
        return;
    }

    auto &grid = this->get_grid(pos);
    if (grid.is_lite() || (this->lite_n >= LITE_MAX)) {
        return;
    }

    grid.info |= CAVE_LITE;
    this->lite_y[this->lite_n] = pos.y;
    this->lite_x[this->lite_n++] = pos.x;
}

void FloorType::set_redraw_at(const Pos2D &pos)
{
    if (!this->contains(pos, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
        return;
    }

    auto &grid = this->get_grid(pos);
    if (grid.is_redraw()) {
        return;
    }

    grid.info |= CAVE_REDRAW;
    this->redraw_points.push_back(pos);
}

/*!
 * @brief プレイヤーの移動で明るさが変わり得る、視界内の壁を記憶と再描画の対象にする
 * @param p_pos_old 移動前のプレイヤーの座標
 * @param p_pos_new 移動後のプレイヤーの座標
 * @details 壁などLOSを通さない地形の明るさは、プレイヤーの側の隣のグリッドで決まる (is_illuminated_at())。
 * プレイヤーの側は縦・横の位置関係の符号だけで決まるので、変わり得るのは移動前と移動後の間 (両端を含む) にある行・列だけ。
 * 視界から出入りするグリッドは update_view() が扱うので、update_view() より前に呼び、移動前の視界にあるグリッドを対象にする。
 */
void FloorType::set_note_and_redraw_walls_lit_from_player_side(const Pos2D &p_pos_old, const Pos2D &p_pos_new)
{
    const auto [y_min, y_max] = std::minmax(p_pos_old.y, p_pos_new.y);
    const auto [x_min, x_max] = std::minmax(p_pos_old.x, p_pos_new.x);
    for (auto i = 0; i < this->view_n; i++) {
        const Pos2D pos(this->view_y[i], this->view_x[i]);
        const auto is_between = ((y_min <= pos.y) && (pos.y <= y_max)) || ((x_min <= pos.x) && (pos.x <= x_max));
        if (!is_between || this->get_grid(pos).has_los_terrain(TerrainKind::MIMIC)) {
            continue;
        }

        this->set_note_and_redraw_at(pos);
    }
}

void FloorType::set_view_at(const Pos2D &pos)
{
    if (!this->contains(pos, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
        return;
    }

    auto &grid = this->get_grid(pos);
    if (grid.is_view() || (this->view_n >= VIEW_MAX)) {
        return;
    }

    grid.info |= CAVE_VIEW;
    this->view_y[this->view_n] = pos.y;
    this->view_x[this->view_n] = pos.x;
    this->view_n++;
}

void FloorType::set_view()
{
    for (auto i = 0; i < this->view_n; i++) {
        const auto y = this->view_y[i];
        const auto x = this->view_x[i];
        const Pos2D pos(y, x);
        auto &grid = this->get_grid(pos);
        grid.info &= ~(CAVE_XTRA);
        if (grid.info & CAVE_TEMP) {
            continue;
        }

        this->set_note_and_redraw_at(pos);
    }
}

void FloorType::set_note_and_redraw()
{
    for (auto i = 0; i < this->lite_n; i++) {
        const auto y = this->lite_y[i];
        const auto x = this->lite_x[i];
        const Pos2D pos(y, x);
        if (this->get_grid(pos).info & CAVE_TEMP) {
            continue;
        }

        this->set_note_and_redraw_at(pos);
    }
}

std::vector<Pos2D> FloorType::reset_lite()
{
    std::vector<Pos2D> points;
    for (auto i = 0; i < this->lite_n; i++) {
        const auto y = this->lite_y[i];
        const auto x = this->lite_x[i];
        const Pos2D pos(y, x);
        auto &grid = this->get_grid(pos);
        grid.info &= ~(CAVE_LITE);
        grid.info |= CAVE_TEMP;
        points.push_back(pos);
    }

    this->lite_n = 0;
    return points;
}

std::vector<Pos2D> FloorType::reset_view()
{
    std::vector<Pos2D> points;
    for (auto i = 0; i < this->view_n; i++) {
        const auto y = this->view_y[i];
        const auto x = this->view_x[i];
        const Pos2D pos(y, x);
        auto &grid = this->get_grid(pos);
        grid.info &= ~(CAVE_VIEW);
        grid.info |= CAVE_TEMP;
        points.push_back(pos);
    }
    this->view_n = 0;
    return points;
}

std::vector<Pos2D> FloorType::collect_temp_mon_lite()
{
    std::vector<Pos2D> points;
    for (auto i = 0; i < this->mon_lite_n; i++) {
        const auto fx = this->mon_lite_x[i];
        const auto fy = this->mon_lite_y[i];
        const auto pos = Pos2D(fy, fx);
        const auto &grid = this->get_grid(pos);
        if (grid.info & CAVE_TEMP) {
            if ((grid.info & (CAVE_VIEW | CAVE_MNLT)) == CAVE_VIEW) {
                this->set_note_and_redraw_at(pos);
            }
        } else if ((grid.info & (CAVE_VIEW | CAVE_MNDK)) == CAVE_VIEW) {
            this->set_note_and_redraw_at(pos);
        }

        points.push_back(pos);
    }

    this->mon_lite_n = 0;
    return points;
}

std::vector<Pos2D> FloorType::collect_redraw_points()
{
    std::vector<Pos2D> points;
    points.reserve(this->redraw_points.size());
    for (const auto &pos : this->redraw_points) {
        if (this->get_grid(pos).is_redraw()) {
            points.push_back(pos);
        }
    }

    this->redraw_points.clear();
    return points;
}

void FloorType::set_mon_lite(const std::vector<Pos2D> &points, size_t end_temp)
{
    for (size_t i = 0; i < end_temp; i++) {
        const auto &pos = points[i];
        const auto &grid = this->get_grid(pos);
        if (grid.info & CAVE_MNLT) {
            if ((grid.info & (CAVE_VIEW | CAVE_TEMP)) == CAVE_VIEW) {
                this->set_note_and_redraw_at(pos);
            }
        } else if ((grid.info & (CAVE_VIEW | CAVE_XTRA)) == CAVE_VIEW) {
            this->set_note_and_redraw_at(pos);
        }

        this->mon_lite_x[this->mon_lite_n] = pos.x;
        this->mon_lite_y[this->mon_lite_n] = pos.y;
        this->mon_lite_n++;
    }

    for (size_t i = end_temp; i < std::size(points); i++) {
        const auto &pos = points[i];
        this->get_grid(pos).info &= ~(CAVE_TEMP | CAVE_XTRA);
    }
}

/*!
 * @brief 指定された座標が地震や階段生成の対象となるマスかを返す。
 * @param pos 指定座標
 * @return 永久地形でなく、かつ該当のマスにアーティファクトが存在しないならばtrue、永久地形かアーティファクトが存在するならばfalse。
 */
bool FloorType::is_grid_changeable(const Pos2D &pos) const
{
    const auto &grid = this->get_grid(pos);
    if (grid.has(TerrainCharacteristics::PERMANENT)) {
        return false;
    }

    for (const auto this_o_idx : grid.o_idx_list) {
        const auto &item = *this->o_list[this_o_idx];
        if (item.is_fixed_or_random_artifact()) {
            return false;
        }
    }

    return true;
}

/*!
 * @brief 所定の位置に上り階段か下り階段を配置する
 * @param pos 配置を試みたいマスの座標
 */
void FloorType::place_random_stairs(const Pos2D &pos)
{
    auto &grid = this->get_grid(pos);
    if (!grid.is_floor() || !grid.o_idx_list.empty()) {
        return;
    }

    auto up_stairs = this->is_underground();
    if (ironman_downward) {
        up_stairs = false;
    }

    auto down_stairs = this->dun_level < this->get_dungeon_definition().maxdepth;
    if (inside_quest(this->get_quest_id()) && (this->dun_level > 1)) {
        down_stairs = false;
    }

    if (down_stairs && up_stairs) {
        if (one_in_(2)) {
            up_stairs = false;
        } else {
            down_stairs = false;
        }
    }

    if (up_stairs) {
        grid.set_terrain_id(TerrainTag::UP_STAIR);
        return;
    }

    if (down_stairs) {
        grid.set_terrain_id(TerrainTag::DOWN_STAIR);
    }
}

void FloorType::set_terrain_id_at(const Pos2D &pos, TerrainTag tag, TerrainKind tk)
{
    this->get_grid(pos).set_terrain_id(tag, tk);
}

void FloorType::set_terrain_id_at(const Pos2D &pos, short terrain_id, TerrainKind tk)
{
    this->get_grid(pos).set_terrain_id(terrain_id, tk);
}

/*!
 * @brief マスにトラップを配置する
 * @param pos 配置したいマスの座標
 */
void FloorType::place_trap_at(const Pos2D &pos)
{
    if (!this->contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
        return;
    }

    auto &grid = this->get_grid(pos);
    if (!grid.is_clean()) {
        return;
    }

    grid.mimic = grid.feat;
    grid.set_terrain_id(this->select_random_trap());
}

/*!
 * @brief フロアサイズを生成する
 *
 * 鉄人フラグ「常に非常に小さいフロアを生成」は、DungeonFeatureTypeを全て無視して1x1ブロックのフロアだけを生成する.
 * 但し、鉄人フラグ「常に普通でない部屋を生成」も同時にONならば、NO_VAULTフラグのないダンジョンでは2×1ブロックのフロアだけを生成する.
 * 初心者フラグのついているダンジョンは、2～4ブロックのフロアを生成する.
 * SMALLESTとLARGESTの両方がついているダンジョンは、1/2の確率でSMALLEST、1/2の確率でLARGESTとみなす.
 * SMALLとLARGEの両方がついているダンジョンは、1/2の確率でSMALL、1/2の確率でLARGEとみなす.
 */
void FloorType::decide_floor_size()
{
    std::pair<int, int> dungeon_block;
    const auto finalizer = util::make_finalizer([&]() {
        this->height = dungeon_block.first * SCREEN_HGT;
        this->width = dungeon_block.second * SCREEN_WID;
    });

    const auto &dungeon = this->get_dungeon_definition();
    if (ironman_smallest_floor) {
        dungeon_block = *dungeon_blocks.cbegin();
        if (ironman_rooms && dungeon.flags.has_not(DungeonFeatureType::NO_VAULT)) {
            dungeon_block = { 2, 1 };
        }

        return;
    }

    if (dungeon.flags.has(DungeonFeatureType::BEGINNER)) {
        dungeon_block = this->select_floor_size_beginner();
        return;
    }

    const auto both_smallest_largest = dungeon.flags.has_all_of({ DungeonFeatureType::SMALLEST, DungeonFeatureType::LARGEST });
    if (both_smallest_largest) {
        dungeon_block = one_in_(2) ? *dungeon_blocks.cbegin() : *dungeon_blocks.crbegin();
        return;
    }

    const auto both_small_large = dungeon.flags.has_all_of({ DungeonFeatureType::SMALL, DungeonFeatureType::LARGE });
    if (both_small_large) {
        dungeon_block = this->select_floor_size();
        return;
    }

    if (const auto selection = this->try_select_largest_floor(); selection) {
        dungeon_block = *selection;
        return;
    }

    if (const auto selection = this->try_select_smallest_floor(); selection) {
        dungeon_block = *selection;
        return;
    }

    dungeon_block = this->select_floor_size();
}

/*!
 * @brief アイテムの抽選回数をランダムに決定する
 * @return 抽選回数
 * @details 40 % で1回、50 % で2回、10 % で3回.
 * モンスターも同一ルーチンだが将来に亘って同一である保証はないので、アイテムはアイテムで定義する
 */
int FloorType::decide_selection_count()
{
    auto count = 1;
    const auto p = randint0(100);
    if (p < 60) {
        count++;
    }

    if (p < 10) {
        count++;
    }

    return count;
}

/*!
 * @brief 初心者フラグのついているダンジョンのフロアサイズを選択する
 * @return 選択されたフロアサイズ (縦のブロック数, 横のブロック数)
 * @details 2ブロック：16%、3ブロック：48%、4ブロック：36% の割合で選択される.
 */
std::pair<int, int> FloorType::select_floor_size_beginner()
{
    constexpr auto size = dungeon_blocks.size() - 1; //!< 最大サイズのフロアは生成しない.
    const auto get_valid_size = []() {
        while (true) {
            const auto selection = dungeon_blocks.at(randint0(size));
            if (const auto area = calc_blocks(selection); (area > MIN_AREA_BLOCKS) && (area <= MEDIUM_AREA_BLOCKS)) {
                return std::make_pair(selection, area);
            }
        }
    };

    const auto [selection1, area1] = get_valid_size();
    const auto [selection2, area2] = get_valid_size();
    return area1 >= area2 ? selection1 : selection2;
}

/*!
 * @brief 最大サイズ以外のフロアサイズをランダムに選択する (4ブロック以下).
 * @return 選択されたフロアサイズ (縦のブロック数, 横のブロック数)
 */
std::pair<int, int> FloorType::select_floor_size_small()
{
    constexpr auto max_blocks_num = dungeon_blocks.size() - 1;
    while (true) {
        const auto selection = dungeon_blocks.at(randint0(max_blocks_num));
        if (calc_blocks(selection) <= MEDIUM_AREA_BLOCKS) {
            return selection;
        }
    }
}

tl::optional<std::pair<int, int>> FloorType::select_floor_size_small_option()
{
    if (!always_small_floor) {
        return tl::nullopt;
    }

    const auto min_area = allow_smallest_floor ? MIN_AREA_BLOCKS : MIN_AREA_BLOCKS * 2;
    const auto max_area = MEDIUM_AREA_BLOCKS;
    const auto size = dungeon_blocks.size() - 1; // 効率上げのため、最大サイズのフロアを最初から除外する.
    auto is_retried_always_small = true;
    while (true) {
        const auto selection = pick_block_size(size, min_area, max_area);
        const auto area = calc_blocks(selection);
        if (area > MEDIUM_AREA_BLOCKS) {
            continue;
        }

        if (is_retried_always_small && ((area == min_area) || (area == MEDIUM_AREA_BLOCKS))) {
            is_retried_always_small = false;
            continue;
        }

        if (area <= MEDIUM_AREA_BLOCKS) {
            return selection;
        }
    }
}

/*!
 * @brief 最小サイズ以外のフロアサイズをランダムに選択する (4ブロック以上).
 * @return 選択されたフロアサイズ (縦のブロック数, 横のブロック数)
 */
std::pair<int, int> FloorType::select_floor_size_large()
{
    const auto max_area = allow_largest_floor ? MAX_AREA_BLOCKS : MAX_AREA_BLOCKS - 1;
    return pick_block_size(dungeon_blocks.size(), MEDIUM_AREA_BLOCKS, max_area);
}

tl::optional<std::pair<int, int>> FloorType::select_floor_size_large_option()
{
    if (!always_large_floor) {
        return tl::nullopt;
    }

    return select_floor_size_large();
}

/*!
 * @brief フロアサイズをランダムに選択する.
 *
 * 大きすぎるフロアも小さすぎるフロアも生成しにくくしている.
 */
std::pair<int, int> FloorType::select_floor_size_normal()
{
    const auto min_area = allow_smallest_floor ? MIN_AREA_BLOCKS : MIN_AREA_BLOCKS * 2;
    const auto max_area = allow_largest_floor ? MAX_AREA_BLOCKS : MAX_AREA_BLOCKS - 1;
    const auto size = dungeon_blocks.size();
    auto is_retried = true;
    while (true) {
        const auto selection = pick_block_size(size, min_area, max_area);
        const auto area = calc_blocks(selection);
        if (is_retried && ((area == min_area) || (area == MAX_AREA_BLOCKS))) {
            is_retried = false;
            continue;
        }

        return selection;
    }
}

std::pair<int, int> FloorType::pick_block_size(size_t size, int min_area, int max_area)
{
    while (true) {
        const auto block_num = randnum0<size_t>(size);
        const auto selection = dungeon_blocks.at(block_num);
        const auto area = calc_blocks(selection);
        if ((area >= min_area) && (area <= max_area)) {
            return selection;
        }
    }
}

int FloorType::calc_blocks(const std::pair<int, int> &block)
{
    return block.first * block.second;
}

void FloorType::set_note_and_redraw_at(const Pos2D &pos)
{
    this->get_grid(pos).info |= CAVE_NOTE;
    this->set_redraw_at(pos);
}

/*!
 * @brief 最大サイズのフロアを選択することを試みる
 *
 * 「常に小さいフロアを生成する」がOFFならば、大きめのフロアが生成され得るダンジョンにおいて確率的に最大面積フロアを生成する
 * @return 最大サイズのフロア、またはnullopt (選択されなかった場合)
 */
tl::optional<std::pair<int, int>> FloorType::try_select_largest_floor() const
{
    const auto &dungeon = this->get_dungeon_definition();
    if (dungeon.flags.has(DungeonFeatureType::LARGEST)) {
        return *dungeon_blocks.crbegin();
    }

    constexpr auto chance_small_floor = 3;
    auto is_largest = allow_largest_floor && !always_small_floor;
    is_largest &= dungeon.flags.has_none_of({ DungeonFeatureType::SMALLEST, DungeonFeatureType::SMALL });
    is_largest &= one_in_(chance_small_floor);
    if (is_largest) {
        return *dungeon_blocks.crbegin();
    }

    return tl::nullopt;
}

/*!
 * @brief 最小サイズのフロアを選択することを試みる
 *
 * 「非常に小さいフロアの生成を可能にする」がONならば、小さめのフロアが生成され得るダンジョンにおいて確率的に最小面積フロアを生成する
 * @return 最小サイズのフロア、またはnullopt (選択されなかった場合)
 */
tl::optional<std::pair<int, int>> FloorType::try_select_smallest_floor() const
{
    const auto &dungeon = this->get_dungeon_definition();
    if (dungeon.flags.has(DungeonFeatureType::SMALLEST)) {
        return *dungeon_blocks.cbegin();
    }

    constexpr auto chance_large_floor = 3;
    auto is_smallest = allow_smallest_floor && !always_large_floor;
    is_smallest &= dungeon.flags.has_none_of({ DungeonFeatureType::LARGEST, DungeonFeatureType::LARGE });
    is_smallest &= one_in_(chance_large_floor);
    if (is_smallest) {
        return *dungeon_blocks.cbegin();
    }

    return tl::nullopt;
}

std::pair<int, int> FloorType::select_floor_size() const
{
    const auto &dungeon = this->get_dungeon_definition();
    const auto is_small = dungeon.flags.has(DungeonFeatureType::SMALL);
    const auto is_large = dungeon.flags.has(DungeonFeatureType::LARGE);
    if (is_small && is_large) {
        if (this->dun_level < 30) {
            return select_floor_size_small();
        }

        if ((30 <= this->dun_level) && (this->dun_level < 60)) {
            return !one_in_(3) ? select_floor_size_small() : select_floor_size_large();
        }

        if ((60 <= this->dun_level) && (this->dun_level < 90)) {
            return one_in_(3) ? select_floor_size_small() : select_floor_size_large();
        }

        return select_floor_size_large();
    }

    if (is_small) {
        return select_floor_size_small();
    }

    if (is_large) {
        return select_floor_size_large();
    }

    if (const auto selection = select_floor_size_small_option(); selection) {
        return *selection;
    }

    if (const auto selection = select_floor_size_large_option(); selection) {
        return *selection;
    }

    return select_floor_size_normal();
}

/*!
 * @brief プレイヤーの周囲に匂いを置く
 * @param p_pos プレイヤーの位置
 * @details 匂いは経過で古くなり、時刻が 254 に達すると古い印を消して巻き戻す。
 * 移動できない地形、視線の通らないマス、隣接表が -1 のマスには置かない。
 */
void FloorType::update_smell(const Pos2D &p_pos)
{
    const int scent_adjust[5][5] = {
        { -1, 0, 0, 0, -1 },
        { 0, 1, 1, 1, 0 },
        { 0, 1, 2, 1, 0 },
        { 0, 1, 1, 1, 0 },
        { -1, 0, 0, 0, -1 },
    };

    if (++this->scent_when == 254) {
        for (const auto &pos : this->get_area()) {
            auto &grid = this->get_grid(pos);
            int w = grid.when;
            grid.when = (w > 128) ? (w - 128) : 0;
        }

        this->scent_when = 126;
    }

    for (auto y = 0; y < 5; y++) {
        for (auto x = 0; x < 5; x++) {
            const auto pos = p_pos + Pos2DVec(y, x) + Pos2DVec(-2, -2);
            if (!this->contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
                continue;
            }

            auto &grid = this->get_grid(pos);
            auto update_when = !grid.has(TerrainCharacteristics::MOVE) && !this->has_closed_door_at(pos);
            update_when |= !grid.has_los();
            update_when |= scent_adjust[y][x] == -1;
            if (update_when) {
                continue;
            }

            grid.when = this->scent_when + scent_adjust[y][x];
        }
    }
}

/*!
 * @brief 到達距離と匂いの印を消す
 */
void FloorType::forget_flow()
{
    for (const auto &pos : this->get_area()) {
        auto &grid = this->get_grid(pos);
        grid.reset_costs();
        grid.reset_dists();
        grid.when = 0;
    }
}

/*!
 * @brief フロア上のアイテムを消す
 * @details アイテムを持つグリッドとモンスターの所持リストも空にする。画面は更新しない。
 * 未知の固定アーティファクトは、保存モードかダンジョン生成前なら未生成に戻す。
 */
void FloorType::wipe_o_list()
{
    for (const auto &[i_idx, item_ptr] : std::views::zip(std::views::iota(0), this->o_list)) {
        if (!item_ptr->is_valid()) {
            continue;
        }

        if (!AngbandWorld::get_instance().character_dungeon || preserve_mode) {
            if (item_ptr->is_fixed_artifact() && !item_ptr->is_known()) {
                item_ptr->set_fixed_artifact_generated(false);
            }
        }

        auto &list = get_o_idx_list_contains(*this, static_cast<OBJECT_IDX>(i_idx));
        list.clear();
    }

    this->o_list.clear();
    this->o_list.push_back(std::make_shared<ItemEntity>()); // 0番にダミーアイテムを用意
}

/*!
 * @brief 起点から距離 d 以内で、視線か射線の通るマスを返す
 * @param pos 起点
 * @param d 距離
 * @param mode PROJECT_LOS のとき視線、それ以外は射線
 * @return 選んだマス
 * @details 条件を満たすまで引き直す
 */
Pos2D FloorType::scatter(const Pos2D &pos, int d, uint32_t mode) const
{
    while (true) {
        const auto ny = rand_spread(pos.y, d);
        const auto nx = rand_spread(pos.x, d);
        const Pos2D pos_neighbor(ny, nx);
        if (!this->contains(pos_neighbor, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
            continue;
        }
        if ((d > 1) && (Grid::calc_distance(pos, pos_neighbor) > d)) {
            continue;
        }
        if (mode & PROJECT_LOS) {
            if (los(*this, pos, pos_neighbor)) {
                return pos_neighbor;
            }

            continue;
        }

        if (projectable(*this, pos, pos_neighbor)) {
            return pos_neighbor;
        }
    }
}

/*!
 * @brief 今いる場所の表示名を返す
 * @return マップ名
 */
std::string FloorType::map_name() const
{
    const auto &quests = QuestList::get_instance();
    auto is_fixed_quest = this->is_in_quest();
    is_fixed_quest &= QuestType::is_fixed(this->quest_number);
    is_fixed_quest &= any_bits(quests.get_quest(this->quest_number).flags, QUEST_FLAG_PRESET);
    if (is_fixed_quest) {
        return _("クエスト", "Quest");
    }

    if (AngbandWorld::get_instance().is_wild_mode()) {
        return _("地上", "Surface");
    }

    if (this->inside_arena) {
        return _("アリーナ", "Arena");
    }

    if (AngbandSystem::get_instance().is_phase_out()) {
        return _("闘技場", "Monster Arena");
    }

    const auto &world = AngbandWorld::get_instance();
    if (!this->is_underground() && world.is_in_any_town()) {
        return world.get_town().get_name();
    }

    return this->get_dungeon_definition().name;
}
