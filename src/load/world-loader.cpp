/*!
 * @file world-loader.cpp
 * @brief ゲーム世界の状態 (ダンジョンの記録・日時など) の読み込み
 */

#include "load/world-loader.h"
#include "floor/dungeon-feeling.h"
#include "load/angband-version-comparer.h"
#include "load/load-util.h"
#include "load/load-zangband.h"
#include "market/bounty.h"
#include "system/angband-system.h"
#include "system/building-type-definition.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/dungeon/dungeon-list.h"
#include "system/dungeon/dungeon-record.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/floor/floor-info.h"
#include "system/floor/town-records.h"
#include "system/floor/wilderness-grid.h"
#include "system/inner-game-data.h"
#include "system/player-type-definition.h"
#include "system/player/player-level.h"
#include "world/world.h"
#include <fmt/format.h>

/*!
 * @brief ダンジョンごとの到達階と訪問済みの印を読み込む
 * @details 最大階層が0以下のダンジョン (荒野) には潜れず、到達階も無いので、記録があれば消す。
 * 到達階を最大階層の0へ切り詰めると DungeonRecord::set_max_level() が例外を投げ、セーブを読み込めなくなるため。
 * 潜れるダンジョンの到達階は、最大階層を超えないよう切り詰める。
 */
static void rd_hengband_dungeons()
{
    const auto &dungeons = DungeonList::get_instance();
    const int dungeons_size = dungeons.size();
    auto &records = DungeonRecords::get_instance();
    const int max = rd_byte();
    for (auto i = 0; i < max; i++) {
        int tmp16s = rd_s16b();
        // Older saves do not distinguish a rumor unlock from an actual visit.
        const auto visited = loading_savefile_version_is_older_than(27) ? tmp16s > 0 : rd_bool();
        if (i >= dungeons_size) {
            continue;
        }

        const auto dungeon_id = i2enum<DungeonId>(i);
        const auto &dungeon = dungeons.get_dungeon(dungeon_id);
        auto &record = records.get_record(dungeon_id);
        record.reset();
        if (tmp16s > 0) {
            record.set_max_level(tmp16s);
            if (visited) {
                record.mark_visited();
            }
        }

        if (dungeon.maxdepth <= 0) {
            record.reset();
            continue;
        }

        if (record.get_max_level() > dungeon.maxdepth) {
            record.set_max_level(dungeon.maxdepth);
        }
    }
}

void rd_dungeons(PlayerType *player_ptr)
{
    if (h_older_than(0, 3, 8)) {
        rd_zangband_dungeon();
    } else {
        rd_hengband_dungeons();
    }

    auto &pl = PlayerLevel::get_instance();
    pl.raise_max_level_to_current();
    player_ptr->max_plv = static_cast<int16_t>(pl.max_level());
}

/*!
 * @brief 現実変容処理の有無及びその残りターン数を読み込む
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void rd_alter_reality(PlayerType *player_ptr)
{
    if (h_older_than(0, 3, 8)) {
        player_ptr->recall_dungeon = DungeonId::ANGBAND;
    } else {
        player_ptr->recall_dungeon = i2enum<DungeonId>(rd_s16b());
    }

    if (h_older_than(1, 5, 0, 0)) {
        player_ptr->alter_reality = 0;
    } else {
        player_ptr->alter_reality = rd_s16b();
    }
}

void set_gambling_monsters()
{
    auto &melee_arena = MeleeArena::get_instance();
    for (auto i = 0; i < NUM_GLADIATORS; i++) {
        const auto monrace_id = i2enum<MonraceId>(rd_s16b());
        uint32_t odds;
        if (h_older_than(0, 3, 4)) {
            odds = rd_s16b();
        } else {
            odds = rd_u32b();
        }

        melee_arena.set_gladiator(i, { monrace_id, odds });
    }
}

/*!
 * @details 自動拾い関係はこれしかないのでworldに突っ込むことにする。必要があれば再分割する
 */
void rd_autopick(PlayerType *player_ptr)
{
    player_ptr->autopick_autoregister = rd_bool();
}

static void rd_world_info(PlayerType *player_ptr)
{
    auto &igd = InnerGameData::get_instance();
    igd.init_turn_limit();
    auto &world = AngbandWorld::get_instance();
    auto &floor = *player_ptr->current_floor_ptr;
    floor.generated_turn = rd_s32b();
    auto &df = DungeonFeeling::get_instance();
    if (h_older_than(1, 7, 0, 4)) {
        df.set_turns(floor.generated_turn);
    } else {
        df.set_turns(rd_s32b());
    }

    world.game_turn = rd_s32b();
    if (h_older_than(0, 3, 12)) {
        world.dungeon_turn = world.game_turn;
    } else {
        world.dungeon_turn = rd_s32b();
    }

    if (h_older_than(1, 0, 13)) {
        set_zangband_game_turns(player_ptr);
    }

    if (h_older_than(0, 3, 13)) {
        world.arena_start_turn = world.game_turn;
    } else {
        world.arena_start_turn = rd_s32b();
    }

    if (h_older_than(0, 0, 3)) {
        determine_daily_bounty(player_ptr);
    } else {
        world.today_mon = i2enum<MonraceId>(rd_s16b());
        world.knows_daily_bounty = rd_s16b() != 0; // 現在bool型だが、かつてモンスター種族IDを保存していた仕様に合わせる
    }
}

void rd_visited_towns()
{
    auto &town_records = TownRecords::get_instance();
    if (h_older_than(0, 3, 9)) {
        town_records.set_visited(TownId::OUTPOST);
        return;
    }

    if (h_older_than(0, 3, 10)) {
        set_zangband_visited_towns();
        return;
    }

    if (loading_savefile_version_is_older_than(24)) {
        const auto tmp32u = rd_u32b();
        EnumClassFlagGroup<TownId> visited_towns;
        migrate_bitflag_to_flaggroup(visited_towns, tmp32u);
        town_records.set_ids(visited_towns);
        return;
    }

    EnumClassFlagGroup<TownId> visited_towns;
    rd_FlagGroup(visited_towns, rd_byte);
    town_records.set_ids(visited_towns);
}

void rd_global_configurations(PlayerType *player_ptr)
{
    auto &system = AngbandSystem::get_instance();
    system.set_seed_flavor(rd_u32b());
    system.set_seed_town(rd_u32b());
    system.set_panic_save(rd_u16b() > 0);
    auto &world = AngbandWorld::get_instance();
    world.total_winner = rd_u16b();
    InnerGameData::get_instance().add_no_score(rd_u16b());

    player_ptr->is_dead = rd_bool();

    DungeonFeeling::get_instance().set_feeling(rd_byte());
    rd_world_info(player_ptr);
}

void load_wilderness_info(PlayerType *player_ptr)
{
    const auto x = rd_s32b();
    const auto y = rd_s32b();
    auto &wilderness = WildernessGrids::get_instance();
    wilderness.set_player_position({ y, x });
    if (h_older_than(0, 3, 13)) {
        wilderness.initialize_position();
    }

    auto &world = AngbandWorld::get_instance();
    if (h_older_than(0, 3, 7)) {
        world.set_wild_mode(false);
    } else {
        world.set_wild_mode(rd_bool());
    }

    if (h_older_than(0, 3, 7)) {
        player_ptr->ambush_flag = false;
    } else {
        player_ptr->ambush_flag = rd_bool();
    }
}

errr analyze_wilderness(void)
{
    const auto wild_x_size = rd_s32b();
    const auto wild_y_size = rd_s32b();
    auto &wilderness = WildernessGrids::get_instance();
    const auto &area = wilderness.get_area();
    if ((wild_y_size > area.height()) || (wild_x_size > area.width())) {
        load_note(fmt::format(_("荒野が大きすぎる({}/{})！", "Wilderness is too big ({}/{})!"), wild_x_size, wild_y_size));
        return 23;
    }

    for (auto x = 0; x < wild_x_size; x++) {
        for (auto y = 0; y < wild_y_size; y++) {
            wilderness.get_grid({ y, x }).set_seed(rd_u32b());
        }
    }

    return 0;
}
