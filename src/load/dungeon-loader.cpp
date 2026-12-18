/*!
 * @file dungeon-loader.cpp
 * @date 2026/12/18
 * @author dis-
 * @brief セーブデータからのダンジョン (現在のフロアと保存済みフロア) の読み込み
 */

#include "load/dungeon-loader.h"
#include "floor/floor-save-util.h"
#include "floor/floor-save.h"
#include "load/angband-version-comparer.h"
#include "load/dummy-loader.h"
#include "load/floor-loader.h"
#include "load/load-util.h"
#include "load/old/load-v1-5-0.h"
#include "save/floor-writer.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-range.h"
#include "world/world.h"
#include <algorithm>

/*!
 * @brief 保存されたフロアを読み込む / Read the dungeon
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return エラーコード
 * @details
 * The monsters/objects must be loaded in the same order
 * that they were stored, since the actual indexes matter.
 */
static errr rd_dungeon(PlayerType *player_ptr)
{
    init_saved_floors(false);
    errr err = 0;
    auto &floor = *player_ptr->current_floor_ptr;
    if (h_older_than(1, 5, 0, 0)) {
        err = rd_dungeon_old(player_ptr);
        if (floor.is_underground()) {
            player_ptr->floor_id = get_unused_floor_id(player_ptr);
            get_sf_ptr(player_ptr->floor_id)->dun_level = floor.dun_level;
        }

        return err;
    }

    max_floor_id = rd_s16b();
    floor.set_dungeon_index(i2enum<DungeonId>(rd_byte())); // @todo セーブデータの方を16ビットにするかdungeon_idxの定義を8ビットにした方が良い.
    if (loading_savefile_version_is_older_than(32)) {
        floor.scent_when = 0;
    } else {
        // 254 になったら 126 に戻すので、それ以上の値は壊れたセーブ。254 を飛び越して古い匂いを薄める処理が起きなくならないよう、読み込みは続けて範囲に収める
        floor.scent_when = std::min<int>(rd_byte(), 253);
    }

    auto num = rd_byte();
    if (num == 0) {
        err = rd_saved_floor(player_ptr, nullptr);
    } else {
        for (int i = 0; i < num; i++) {
            saved_floors[i] = rd_saved_floor_header();
        }

        for (int i = 0; i < num; i++) {
            saved_floor_type *sf_ptr = &saved_floors[i];
            if (!is_saved_floor(sf_ptr)) {
                continue;
            }
            if (rd_byte() != 0) {
                continue;
            }

            err = rd_saved_floor(player_ptr, sf_ptr);
            if (err) {
                break;
            }

            if (!save_floor(player_ptr, sf_ptr, SLF_SECOND)) {
                err = 182;
            }

            if (err) {
                break;
            }
        }

        if (err == 0) {
            if (!load_floor(player_ptr, get_sf_ptr(player_ptr->floor_id), SLF_SECOND)) {
                err = 183;
            }
        }

        // latest_visit_mark の復元。
        // 全ての保存フロアについての visit_mark の最大値 + 1 とする。
        for (int i = 0; i < num; ++i) {
            const uint32_t next_visit_mark = saved_floors[i].visit_mark + 1;
            if (next_visit_mark > latest_visit_mark) {
                latest_visit_mark = next_visit_mark;
            }
        }
    }

    switch (err) {
    case 151:
        load_note(_("アイテムの配列が大きすぎる！", "Too many object entries!"));
        break;

    case 152:
        load_note(_("アイテム配置エラー", "Object allocation error"));
        break;

    case 161:
        load_note(_("モンスターの配列が大きすぎる！", "Too many monster entries!"));
        break;

    case 162:
        load_note(_("モンスター配置エラー", "Monster allocation error"));
        break;

    case 171:
        load_note(_("保存されたフロアのダンジョンデータが壊れています！", "Dungeon data of saved floors are broken!"));
        break;

    case 182:
        load_note(_("テンポラリ・ファイルを作成できません！", "Failed to make temporary files!"));
        break;

    case 183:
        load_note(_("Error 183", "Error 183"));
        break;
    }

    AngbandWorld::get_instance().character_dungeon = true;
    return err;
}

namespace {
/*!
 * @brief 荒野を指している帰還先と、荒野の地下に立っているフロアを、潜れるダンジョンへ戻す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 荒野の N 階に立ったまま保存されたセーブがある。帰還の発動と階段の使用が同じターンに重なったフロアである。
 * そのフロアで帰還が発動すると、帰還先にも荒野が書かれる。荒野には潜れないので、帰還先が荒野なら鉄獄にする。
 * フロアは帰還先として覚えたダンジョンのものなので、ダンジョンをそこへ戻す。
 * 荒野のままにすると、到着の処理が荒野に到達階を記録し、帰還先の一覧に荒野が並ぶため。
 * クエストのフロアは荒野のまま階層を持つので対象にしない。
 */
void restore_enterable_dungeons(PlayerType *player_ptr)
{
    if (player_ptr->recall_dungeon == DungeonId::WILDERNESS) {
        player_ptr->recall_dungeon = DungeonId::ANGBAND;
    }

    auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.is_underground() || floor.is_in_quest() || (floor.dungeon_id != DungeonId::WILDERNESS)) {
        return;
    }

    floor.set_dungeon_index(player_ptr->recall_dungeon);
}
}

/*!
 * @brief セーブデータからダンジョンを復元する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return エラーコード。成功なら 0
 */
errr restore_dungeon(PlayerType *player_ptr)
{
    if (player_ptr->is_dead) {
        auto &quests = QuestList::get_instance();
        for (const auto quest_id : RANDOM_QUEST_ID_RANGE) {
            quests.get_quest(quest_id).get_bounty().misc_flags.reset(MonsterMiscType::QUESTOR);
        }

        return 0;
    }

    load_note(_("ダンジョン復元中...", "Restoring Dungeon..."));
    if (rd_dungeon(player_ptr)) {
        load_note(_("ダンジョンデータ読み込み失敗", "Error reading dungeon data"));
        return 34;
    }

    restore_enterable_dungeons(player_ptr);
    rd_ghost();
    auto tmp32s = rd_s32b();
    strip_bytes(tmp32s);
    return 0;
}
