/*!
 * @file world-movement-processor.cpp
 * @date 2026/12/18
 * @author dis-
 * @brief 帰還・フロア・リセットなど、時間経過で起きるフロア移動の処理
 */

#include "world/world-movement-processor.h"
#include "cmd-io/cmd-save.h"
#include "core/disturbance.h"
#include "dungeon/quest.h"
#include "floor/floor-mode-changer.h"
#include "game-option/birth-options.h"
#include "game-option/play-record-options.h"
#include "game-option/special-options.h"
#include "io/write-diary.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/dungeon/dungeon-record.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/floor/floor-info.h"
#include "system/floor/wilderness-grid.h"
#include "system/monrace/monrace-definition.h"
#include "system/player-type-definition.h"
#include "util/enum-range.h"
#include "view/display-messages.h"
#include "world/world.h"

/*!
 * @brief プレイヤーの現在ダンジョンIDと階層に応じて、ダンジョン内ランクエの自動放棄を行う
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void check_random_quest_auto_failure(PlayerType *player_ptr)
{
    auto &quests = QuestList::get_instance();
    const auto &floor = *player_ptr->current_floor_ptr;
    if (floor.dungeon_id != DungeonId::ANGBAND) {
        return;
    }

    auto &world = AngbandWorld::get_instance();
    for (auto quest_id : RANDOM_QUEST_ID_RANGE) {
        auto &quest = quests.get_quest(quest_id);
        auto is_taken_quest = (quest.type == QuestKindType::RANDOM);
        is_taken_quest &= (quest.status == QuestStatusType::TAKEN);
        is_taken_quest &= (quest.level < floor.dun_level);
        if (!is_taken_quest) {
            continue;
        }

        quest.status = QuestStatusType::FAILED;
        quest.complev = (byte)player_ptr->lev;
        world.play_time.update();
        quest.comptime = world.play_time.elapsed_sec();
        quest.get_bounty().misc_flags.reset(MonsterMiscType::QUESTOR);
    }
}

/*!
 * @brief 10ゲームターンが進行するごとに帰還の残り時間カウントダウンと発動を処理する。
 * / Handle involuntary movement once every 10 game turns
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 保存の対象になるダンジョンのフロアにいて、階段などで同じゲームターンのうちにフロアを去る途中なら、発動だけを移動先のフロアの次の10ゲームターンへ送る。
 * 去る途中のフロア移動の指定 (階段のつながりなど) が残ったまま帰還の行き先を書き込むと、
 * 移動先の保存済みフロアの階層と荒野が組み合わさるため。
 * 発動しないカウントダウンは去る途中でも減らし、帰還の時期を変えない。
 * 地上やクエストのフロアは保存の対象でなく、保存済みフロアへつながらないので、そこを去る途中の発動は送らない。
 * テレポート・レベルやクエストの入口は去る前に移動先の階層を書くため、階層ではなく今いるフロアが保存の対象かどうかで見分ける。
 */
void execute_recall(PlayerType *player_ptr)
{
    if (player_ptr->word_recall == 0) {
        return;
    }

    if (player_ptr->leaving && (player_ptr->word_recall == 1) && player_ptr->in_saved_floor()) {
        return;
    }

    player_ptr->word_recall--;
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    if (player_ptr->word_recall != 0) {
        return;
    }

    if (autosave_l && !AngbandSystem::get_instance().is_phase_out()) {
        request_auto_save();
    }

    disturb(player_ptr, false, true);
    auto &floor = *player_ptr->current_floor_ptr;
    if (floor.is_underground() || floor.is_in_quest() || floor.is_entering_dungeon()) {
        msg_print(_("上に引っ張りあげられる感じがする！", "You feel yourself yanked upwards!"));
        if (floor.is_underground()) {
            player_ptr->recall_dungeon = floor.dungeon_id;
        }
        if (record_stair) {
            exe_write_diary(floor, DiaryKind::RECALL, floor.dun_level);
        }

        floor.dun_level = 0;
        floor.reset_dungeon_index();
        leave_quest_check(player_ptr);
        leave_tower_check(player_ptr);
        floor.quest_number = QuestId::NONE;
        player_ptr->leaving = true;
        sound(SoundKind::TPLEVEL);
        return;
    }

    msg_print(_("下に引きずり降ろされる感じがする！", "You feel yourself yanked downwards!"));
    floor.set_dungeon_index(player_ptr->recall_dungeon);
    if (record_stair) {
        exe_write_diary(floor, DiaryKind::RECALL, floor.dun_level);
    }

    floor.dun_level = DungeonRecords::get_instance().get_record(floor.dungeon_id).get_max_level();
    if (!floor.is_underground()) {
        floor.dun_level = 1;
    }
    if (ironman_nightmare && !randint0(666) && (floor.dungeon_id == DungeonId::ANGBAND)) {
        if (floor.dun_level < 50) {
            floor.dun_level *= 2;
        } else if (floor.dun_level < 99) {
            floor.dun_level = (floor.dun_level + 99) / 2;
        } else if (floor.dun_level > 100) {
            floor.dun_level = floor.get_dungeon_definition().maxdepth - 1;
        }
    }

    auto &world = AngbandWorld::get_instance();
    if (world.is_wild_mode()) {
        WildernessGrids::get_instance().set_player_position(player_ptr->get_position());
    } else {
        player_ptr->oldpx = player_ptr->x;
        player_ptr->oldpy = player_ptr->y;
    }

    world.set_wild_mode(false);

    /*
     * Clear all saved floors
     * and create a first saved floor
     */
    FloorChangeModesStore::get_instace()->set(FloorChangeMode::FIRST_FLOOR);
    player_ptr->leaving = true;

    check_random_quest_auto_failure(player_ptr);
    sound(SoundKind::TPLEVEL);
}

/*!
 * @brief 10ゲームターンが進行するごとにフロア・リセット/現実変容の残り時間カウントダウンと発動を処理する。
 * / Handle involuntary movement once every 10 game turns
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void execute_floor_reset(PlayerType *player_ptr)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    if (player_ptr->alter_reality == 0) {
        return;
    }

    player_ptr->alter_reality--;
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    if (player_ptr->alter_reality != 0) {
        return;
    }

    disturb(player_ptr, false, true);
    if (!inside_quest(floor.get_quest_id()) && floor.is_underground()) {
        if (autosave_l && !AngbandSystem::get_instance().is_phase_out()) {
            request_auto_save();
        }

        msg_print(_("世界が変わった！", "The world changes!"));
        FloorChangeModesStore::get_instace()->set(FloorChangeMode::FIRST_FLOOR);
        player_ptr->leaving = true;
    } else {
        msg_print(_("世界が少しの間変化したようだ。", "The world seems to change for a moment!"));
    }

    sound(SoundKind::TPLEVEL);
}
