/*!
 * @file scene-table-floor.cpp
 * @brief フロアの状況に応じたBGM設定処理実装
 */

#include "main/scene-table-floor.h"
#include "dungeon/quest.h"
#include "floor/dungeon-feeling.h"
#include "main/music-definitions-table.h"
#include "system/angband-system.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/terminal-request.h"
#include "util/enum-converter.h"
#include "world/world.h"

using scene_feel_func = bool (*)(PlayerType *player_ptr, scene_type *value);

static bool scene_basic(PlayerType *player_ptr, scene_type *value)
{
    if (player_ptr->ambush_flag) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);
        value->val = MUSIC_BASIC_AMBUSH;
        return true;
    }

    if (AngbandWorld::get_instance().is_wild_mode()) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);
        value->val = MUSIC_BASIC_WILD;
        return true;
    }

    if (player_ptr->current_floor_ptr->inside_arena) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);
        value->val = MUSIC_BASIC_ARENA;
        return true;
    }

    if (AngbandSystem::get_instance().is_phase_out()) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);
        value->val = MUSIC_BASIC_BATTLE;
        return true;
    }

    return false;
}

static bool scene_quest(PlayerType *player_ptr, scene_type *value)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto quest_id = floor.get_quest_id();
    const bool enable = (inside_quest(quest_id));
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_QUEST);
        value->val = enum2i(quest_id);
    }

    return enable;
}

static bool scene_quest_basic(PlayerType *player_ptr, scene_type *value)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto quest_id = floor.get_quest_id();
    const bool enable = (inside_quest(quest_id));
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);
        value->val = MUSIC_BASIC_QUEST;
    }

    return enable;
}

static bool scene_town(PlayerType *player_ptr, scene_type *value)
{
    const auto &world = AngbandWorld::get_instance();
    const auto enable = !player_ptr->current_floor_ptr->is_underground() && world.is_in_any_town();
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_TOWN);
        value->val = world.get_town_index();
    }
    return enable;
}

static bool scene_town_basic(PlayerType *player_ptr, scene_type *value)
{
    const auto enable = !player_ptr->current_floor_ptr->is_underground() && AngbandWorld::get_instance().is_in_any_town();
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);
        value->val = MUSIC_BASIC_TOWN;
    }
    return enable;
}

static bool scene_field(PlayerType *player_ptr, scene_type *value)
{
    const auto player_level = PlayerLevel::get_instance().current();
    const auto enable = !player_ptr->current_floor_ptr->is_underground();
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);

        if (player_level >= 45) {
            value->val = MUSIC_BASIC_FIELD3;
        } else if (player_level >= 25) {
            value->val = MUSIC_BASIC_FIELD2;
        } else {
            value->val = MUSIC_BASIC_FIELD1;
        }
    }
    return enable;
}

static bool scene_dungeon_feeling(PlayerType *player_ptr, scene_type *value)
{
    (void)player_ptr; //!< @details 関数ポインタの都合、後で消す.
    const auto feeling = DungeonFeeling::get_instance().get_feeling();
    const auto enable = (feeling >= 2) && (feeling <= 5);
    if (!enable) {
        return enable;
    }

    value->type = enum2i(TerminalRequest::MUSIC_BASIC);
    if (feeling == 2) {
        value->val = MUSIC_BASIC_DUN_FEEL2;
    } else {
        value->val = MUSIC_BASIC_DUN_FEEL1;
    }

    return enable;
}

static bool scene_dungeon(PlayerType *player_ptr, scene_type *value)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto enable = floor.is_underground();
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_DUNGEON);
        value->val = enum2i(floor.dungeon_id);
    }
    return enable;
}

static bool scene_dungeon_basic(PlayerType *player_ptr, scene_type *value)
{
    const auto enable = player_ptr->current_floor_ptr->is_underground();
    if (enable) {
        value->type = enum2i(TerminalRequest::MUSIC_BASIC);

        const auto dun_level = player_ptr->current_floor_ptr->dun_level;
        if (dun_level >= 80) {
            value->val = MUSIC_BASIC_DUN_HIGH;
        } else if (dun_level >= 40) {
            value->val = MUSIC_BASIC_DUN_MED;
        } else {
            value->val = MUSIC_BASIC_DUN_LOW;
        }
    }
    return enable;
}

static bool scene_mute(PlayerType *player_ptr, scene_type *value)
{
    (void)player_ptr;
    value->type = enum2i(TerminalRequest::MUSIC_MUTE);
    value->val = 0;
    return true;
}

/*! シチュエーション選択のフォールバック設定。
 * 先頭から適用する（先にある方を優先する）。
 */
std::vector<scene_feel_func> scene_floor_def_list = {
    // scene_basic : ambush, wild, arena, battleの判定
    scene_basic,
    // scene_quest : questの判定（クエストの個別BGMを指定）
    scene_quest,
    // scene_quest_basic : questの判定 (Basicのquest指定)
    scene_quest_basic,
    // scene_town : townの判定（町の個別BGMを指定）
    scene_town,
    // scene_town_basic : townの判定 (Basicのtown指定)
    scene_town_basic,
    // scene_field : field1/2/3の判定（プレイヤーレベル25未満、25以上45未満、45以上時の荒野）
    scene_field,
    // scene_dungeon_feeling : feed1/2の判定（ダンジョンの雰囲気が「悪い予感」～「とても危険」、「死の幻」）
    scene_dungeon_feeling,
    // scene_dungeon : dungeonの判定（ダンジョンの個別BGMを指定）
    scene_dungeon,
    // scene_dungeon_basic : dun_low/med/highの判定（ダンジョンレベルが40未満、40以上80未満、80以上）
    scene_dungeon_basic,
    // scene_mute : 最後にミュートを配置する
    scene_mute
};

int get_scene_floor_count()
{
    return scene_floor_def_list.size();
}

/*!
 * @brief 現在の条件でフロアのBGM選曲をリストに設定する。
 * @details リストのfrom_indexの位置から、get_scene_floor_count()で得られる個数分設定する。
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param list BGM選曲リスト
 * @param from_index リストの更新開始位置
 */
void refresh_scene_floor(PlayerType *player_ptr, scene_type_list &list, int from_index)
{
    for (auto func : scene_floor_def_list) {
        scene_type &item = list[from_index];
        if (!func(player_ptr, &item)) {
            // Note -- 特に定義を設けていないが、type = 0は無効な値とする。
            item.type = 0;
            item.val = 0;
        }
        ++from_index;
    }
}
