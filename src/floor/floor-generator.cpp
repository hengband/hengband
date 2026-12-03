/*!
 * @brief ダンジョンの生成 / Dungeon generation
 * @date 2014/01/04
 * @author
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke\n
 * This software may be copied and distributed for educational, research,\n
 * and not for profit purposes provided that this copyright and statement\n
 * are included in all such copies.  Other copyrights may also apply.\n
 * 2014 Deskull rearranged comment for Doxygen. \n
 */

#include "floor/floor-generator.h"
#include "floor/cave-generator.h"
#include "floor/fixed-map-generator.h"
#include "floor/floor-events.h"
#include "floor/floor-save.h" //!< @todo precalc_cur_num_of_pet() が依存している、違和感.
#include "floor/floor-util.h"
#include "floor/wild.h"
#include "game-option/play-record-options.h"
#include "grid/grid.h"
#include "io/write-diary.h"
#include "market/arena-entry.h"
#include "monster-floor/monster-generator.h"
#include "monster-floor/monster-remover.h"
#include "monster-floor/place-monster-types.h"
#include "monster/monster-update.h"
#include "monster/monster-util.h"
#include "system/building-type-definition.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-fixed-map.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "term/z-rand.h"
#include "term/z-util.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include "window/main-window-util.h"
#include "world/world.h"
#include <algorithm>
#include <array>
#include <fmt/format.h>
#include <stack>

/*!
 * @brief 闘技場のフロアの土台を作る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details フロア全体を光る永久壁で埋め、画面に収まる範囲の内側を床にする
 */
static void build_arena_ground(PlayerType *player_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    for (const auto &pos : Rect2D(0, 0, MAX_HGT - 1, MAX_WID - 1)) {
        auto &grid = floor.get_grid(pos);
        place_grid(player_ptr, grid, GB_SOLID_PERM);
        grid.add_info(CAVE_GLOW | CAVE_MARK);
    }

    for (const auto &pos : Rect2D(0, 0, SCREEN_HGT - 1, SCREEN_WID - 1).resized(-1)) {
        floor.get_grid(pos).set_terrain_id(TerrainTag::FLOOR);
    }
}

/*!
 * @brief 闘技場を囲む壁と四隅の柱を作る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param bottom_wall_rows 下の壁の厚さ (段数、1 以上)
 * @return 壁を含めた闘技場の範囲
 * @details 上の壁の厚さは 6 段 (範囲の上端から 5 段下まで) で、闘技場の門と観客席のガラスの壁はこれに合わせて置く
 */
static Rect2D build_arena_walls(PlayerType *player_ptr, int bottom_wall_rows)
{
    const Rect2D arena({ SCREEN_HGT / 2, SCREEN_WID / 2 }, Pos2DVec(10, 32));
    const auto y_height = arena.top_left.y;
    const auto y_depth = arena.bottom_right.y;
    const auto x_left = arena.top_left.x;
    const auto x_right = arena.bottom_right.x;
    auto &floor = *player_ptr->current_floor_ptr;
    const auto place_wall = [&](const Pos2D &pos) {
        auto &grid = floor.get_grid(pos);
        place_grid(player_ptr, grid, GB_EXTRA_PERM);
        grid.add_info(CAVE_GLOW | CAVE_MARK);
    };
    const auto place_walls = [&](const Rect2D &rect) {
        for (const auto &pos : rect) {
            place_wall(pos);
        }
    };

    place_walls({ y_height, x_left, y_height + 5, x_right });
    place_walls({ y_depth - bottom_wall_rows + 1, x_left, y_depth, x_right });
    place_walls({ y_height, x_left, y_depth, x_left + 17 });
    place_walls({ y_height, x_right - 17, y_depth, x_right });
    place_wall({ y_height + 6, x_left + 18 });
    place_wall({ y_depth - bottom_wall_rows, x_left + 18 });
    place_wall({ y_height + 6, x_right - 18 });
    place_wall({ y_depth - bottom_wall_rows, x_right - 18 });
    return arena;
}

/*!
 * @brief 闘技場用のアリーナ地形を作成する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return プレイヤーを置く位置 (闘技場の門)
 */
static Pos2D build_arena(PlayerType *player_ptr)
{
    const auto arena = build_arena_walls(player_ptr, 6);
    const Pos2D pos(arena.top_left.y + 5, arena.center().x);
    auto &grid = player_ptr->current_floor_ptr->get_grid(pos);
    grid.feat = TerrainList::get_instance().get_terrain_id("ARENA_GATE");
    grid.add_info(CAVE_GLOW | CAVE_MARK);
    return pos;
}

/*!
 * @brief 挑戦時闘技場への入場処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 互換性のため、『森トロル』など地上と闘技場の両方に出現するユニークを撃破した際の不戦勝処理を残している
 * @todo v3.0正式版リリース以降に上記を削除する
 */
static void generate_challenge_arena(PlayerType *player_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    floor.height = SCREEN_HGT;
    floor.width = SCREEN_WID;
    build_arena_ground(player_ptr);
    const auto pos = build_arena(player_ptr);
    if (!player_ptr->try_set_position(pos)) {
        return;
    }

    auto &entries = ArenaEntryList::get_instance();
    const auto &monrace = entries.get_monrace();
    if (place_specific_monster(player_ptr, player_ptr->y + 5, player_ptr->x, monrace.idx, PM_NO_KAGE | PM_NO_PET)) {
        return;
    }

    AngbandWorld::get_instance().set_arena(true);
    entries.increment_entry();
    msg_print(_("相手は欠場した。あなたの不戦勝だ。", "The enemy is unable to appear. You won by default."));
}

/*!
 * @brief モンスター闘技場のフロア生成
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return プレイヤーを置く位置 (観客席の入口)
 */
static Pos2D build_battle(PlayerType *player_ptr)
{
    const auto arena = build_arena_walls(player_ptr, 4);
    const auto y_height = arena.top_left.y;
    auto &floor = *player_ptr->current_floor_ptr;
    for (auto y = y_height + 1; y <= y_height + 5; y++) {
        const auto inset = 20 + 2 * (y_height + 5 - y);
        for (auto x = arena.top_left.x + inset; x <= arena.bottom_right.x - inset; x++) {
            floor.get_grid({ y, x }).set_terrain_id(TerrainTag::PERMANENT_GLASS_WALL);
        }
    }

    const Pos2D pos(y_height + 1, arena.center().x);
    auto &grid = floor.get_grid(pos);
    grid.feat = TerrainList::get_instance().get_terrain_id("BUILDING_3");
    grid.add_info(CAVE_GLOW | CAVE_MARK);
    return pos;
}

/*!
 * @brief モンスター闘技場への導入処理
 * @param player_ptr プレイヤーへの参照ポインタ
 */
static void generate_gambling_arena(PlayerType *player_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    build_arena_ground(player_ptr);
    const auto pos = build_battle(player_ptr);
    if (!player_ptr->try_set_position(pos)) {
        return;
    }

    const auto &melee_arena = MeleeArena::get_instance();
    for (auto i = 0; i < NUM_GLADIATORS; i++) {
        const auto &gladiator = melee_arena.get_gladiator(i);
        const Pos2D m_pos(player_ptr->y + 8 + (i / 2) * 4, player_ptr->x - 2 + (i % 2) * 4);
        constexpr auto mode = PM_NO_KAGE | PM_NO_PET;
        const auto m_idx = place_specific_monster(player_ptr, m_pos.y, m_pos.x, gladiator.monrace_id, mode);
        if (m_idx > 0) {
            floor.m_list[*m_idx].set_friendly();
        }
    }

    for (short i = 1; i < floor.m_max; i++) {
        auto &monster = floor.m_list[i];
        if (!monster.is_valid()) {
            continue;
        }

        monster.mflag2.set({ MonsterConstantFlagType::MARK, MonsterConstantFlagType::SHOW });
        update_monster(player_ptr, i, false);
    }
}

/*!
 * @brief 固定マップクエストのフロア生成 / Generate a quest level
 * @param player_ptr プレイヤーへの参照ポインタ
 */
static void generate_fixed_floor(PlayerType *player_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    for (const auto &pos : floor.get_area()) {
        place_bold(player_ptr, pos.y, pos.x, GB_SOLID_PERM);
    }

    auto &quest = QuestList::get_instance().get_quest(floor.quest_number);
    const auto fixed_map = QuestFixedMapList::get_instance().find(floor.quest_number);
    if (fixed_map) {
        apply_quest_metadata(*fixed_map, quest);
    }

    floor.base_level = quest.level;
    floor.dun_level = floor.base_level;
    floor.object_level = floor.base_level;
    floor.monster_level = floor.base_level;
    if (record_stair) {
        exe_write_diary_quest(player_ptr, DiaryKind::TO_QUEST, floor.quest_number);
    }

    get_mon_num_prep_enum(player_ptr, floor.get_monrace_hook());
    init_flags = INIT_CREATE_DUNGEON;
    if (fixed_map && fixed_map->has_map()) {
        if (const auto result = generate_quest_floor_from_json(player_ptr, quest, *fixed_map); !result) {
            constexpr auto message = _("クエスト {} の固定マップ生成に失敗しました (コード {})", "Failed to generate fixed map for quest {} (code {})");
            quit(fmt::format(message, enum2i(floor.quest_number), static_cast<int>(result.error())));
        }
    }
}

/*!
 * @brief フロアに存在する全マスの記憶状態を初期化する / Wipe all unnecessary flags after grid_array generation
 */
void wipe_generate_random_floor_flags(FloorType &floor)
{
    for (const auto &pos : floor.get_area()) {
        floor.get_grid(pos).info &= ~(CAVE_MASK);
    }

    if (floor.is_underground()) {
        for (const auto &pos : floor.get_area(FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
            floor.get_grid(pos).info |= CAVE_UNSAFE;
        }
    }
}

static short select_terrain_generation_change(short terrain_id)
{
    const auto &terrain = TerrainList::get_instance().get_terrain(terrain_id);
    if (terrain.generation_changes.empty()) {
        return terrain_id;
    }

    const auto chance = randint1(100);
    auto cumulative_probability = 0;
    for (const auto &change : terrain.generation_changes) {
        cumulative_probability += change.probability;
        if (chance <= cumulative_probability) {
            return change.result;
        }
    }

    return terrain_id;
}

void apply_terrain_generation_changes(FloorType &floor)
{
    for (const auto &pos : floor.get_area()) {
        auto &grid = floor.get_grid(pos);
        grid.feat = select_terrain_generation_change(grid.feat);
    }
}

/*!
 * @brief フロアの全情報を初期化する / Clear and empty floor.
 * @parama player_ptr プレイヤーへの参照ポインタ
 */
void clear_cave(PlayerType *player_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    floor.o_list.clear();
    floor.o_list.push_back(std::make_shared<ItemEntity>()); // 0番にダミーアイテムを用意

    MonraceList::get_instance().reset_current_numbers();
    for (auto &monster : floor.m_list) {
        monster.wipe();
    }
    floor.m_max = 1;
    floor.m_cnt = 0;
    floor.clear_mproc();

    precalc_cur_num_of_pet();
    for (POSITION y = 0; y < MAX_HGT; y++) {
        for (POSITION x = 0; x < MAX_WID; x++) {
            auto &grid = floor.grid_array[y][x];
            grid.info = 0;
            grid.feat = 0;
            grid.o_idx_list.clear();
            grid.m_idx = 0;
            grid.special = 0;
            grid.mimic = 0;
            grid.reset_costs();
            grid.reset_dists();
            grid.when = 0;
        }
    }

    floor.base_level = floor.dun_level;
    floor.monster_level = floor.base_level;
    floor.object_level = floor.base_level;
}

typedef bool (*IsWallFunc)(const FloorType &, int, int);

// (y,x) がプレイヤーが通れない永久地形かどうかを返す。
static bool is_permanent_blocker(const FloorType &floor, const int y, const int x)
{
    const auto &flags = floor.get_grid({ y, x }).get_terrain().flags;
    return flags.has(TerrainCharacteristics::PERMANENT) && flags.has_not(TerrainCharacteristics::MOVE);
}

static void floor_is_connected_dfs(const FloorType &floor, const IsWallFunc is_wall, const int y_start, const int x_start, bool *const visited)
{
    // clang-format off
    static const int DY[8] = { -1, -1, -1,  0, 0,  1, 1, 1 };
    static const int DX[8] = { -1,  0,  1, -1, 1, -1, 0, 1 };
    // clang-format on

    const int h = floor.height;
    const int w = floor.width;
    const int start = w * y_start + x_start;

    // 深さ優先探索用のスタック。
    // 最大フロアサイズが h=66, w=198 なので、スタックオーバーフロー防止のため再帰は使わない。
    std::stack<int> stk;

    stk.emplace(start);
    visited[start] = true;

    while (!stk.empty()) {
        const int cur = stk.top();
        stk.pop();
        const int y = cur / w;
        const int x = cur % w;

        for (int i = 0; i < 8; ++i) {
            const int y_nxt = y + DY[i];
            const int x_nxt = x + DX[i];
            if (y_nxt < 0 || h <= y_nxt || x_nxt < 0 || w <= x_nxt) {
                continue;
            }
            const int nxt = w * y_nxt + x_nxt;
            if (visited[nxt]) {
                continue;
            }
            if (is_wall(floor, y_nxt, x_nxt)) {
                continue;
            }

            stk.emplace(nxt);
            visited[nxt] = true;
        }
    }
}

// 現在のフロアが連結かどうかを返す。
// 各セルの8近傍は互いに移動可能とし、is_wall が真を返すセルのみを壁とみなす。
//
// 連結成分数が 0 の場合、偽を返す。
static bool floor_is_connected(const FloorType &floor, const IsWallFunc is_wall)
{
    static std::array<bool, MAX_HGT * MAX_WID> visited;

    const int h = floor.height;
    const int w = floor.width;

    std::fill(begin(visited), end(visited), false);

    int n_component = 0; // 連結成分数

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int idx = w * y + x;
            if (visited[idx]) {
                continue;
            }
            if (is_wall(floor, y, x)) {
                continue;
            }

            if (++n_component >= 2) {
                break;
            }
            floor_is_connected_dfs(floor, is_wall, y, x, visited.data());
        }
    }

    return n_component == 1;
}

/*!
 * ダンジョンのランダムフロアを生成する / Generates a random dungeon level -RAK-
 * @parama player_ptr プレイヤーへの参照ポインタ
 * @note Hack -- regenerate any "overflow" levels
 */
void generate_floor(PlayerType *player_ptr)
{
    auto &floor = *player_ptr->current_floor_ptr;
    const auto is_wild_mode = AngbandWorld::get_instance().is_wild_mode();
    for (int num = 0; true; num++) {
        tl::optional<std::string> why;
        auto should_apply_terrain_generation_changes = true;
        clear_cave(player_ptr);
        player_ptr->x = player_ptr->y = 0;
        if (floor.inside_arena) {
            generate_challenge_arena(player_ptr);
        } else if (AngbandSystem::get_instance().is_phase_out()) {
            generate_gambling_arena(player_ptr);
        } else if (floor.is_in_quest()) {
            generate_fixed_floor(player_ptr);
        } else if (!floor.is_underground()) {
            if (is_wild_mode) {
                wilderness_gen_small(player_ptr);
            } else {
                wilderness_gen(player_ptr);
            }
        } else {
            floor.decide_floor_size();
            panel_row_min = floor.height;
            panel_col_min = floor.width;
            why = cave_gen(player_ptr);
            should_apply_terrain_generation_changes = false;
        }

        if (!why && should_apply_terrain_generation_changes) {
            apply_terrain_generation_changes(floor);
        }

        if (floor.o_list.size() >= MAX_FLOOR_ITEMS) {
            why = _("アイテムが多すぎる", "too many objects");
        } else if (floor.m_max >= MAX_FLOOR_MONSTERS) {
            why = _("モンスターが多すぎる", "too many monsters");
        }

        // ダンジョン内フロアが連結でない(永久壁で区切られた孤立部屋がある)場合、
        // 狂戦士でのプレイに支障をきたしうるので再生成する。
        // 地上、荒野マップ、クエストでは連結性判定は行わない。
        // TODO: 本来はダンジョン生成アルゴリズム自身で連結性を保証するのが理想ではある。
        const auto check_conn = !why && floor.is_underground() && !floor.is_in_quest();
        if (check_conn && !floor_is_connected(floor, is_permanent_blocker)) {
            // 一定回数試しても連結にならないなら諦める。
            if (num >= 1000) {
                plog("cannot generate connected floor. giving up...");
            } else {
                why = _("フロアが連結でない", "floor is not connected");
            }
        }

        if (!why) {
            break;
        }

        msg_print(_("生成やり直し({})", "Generation restarted ({})"), *why);
        wipe_o_list(floor);
        wipe_monsters_list(player_ptr);
    }

    glow_deep_lava_and_bldg(player_ptr);
    floor.enter_dungeon(false);
    wipe_generate_random_floor_flags(floor);
}
