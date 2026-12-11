/*!
 * @file monster-status-setter.cpp
 * @date 2026/12/08
 * @author Hourier
 * @brief ペット化、敵対化、時間停止をモンスターへ設定する
 */

#include "monster/monster-status-setter.h"
#include "avatar/avatar.h"
#include "cmd-visual/cmd-draw.h"
#include "core/stuff-handler.h"
#include "dungeon/quest-completion-checker.h"
#include "monster-race/monster-kind-mask.h"
#include "monster/monster-describer.h"
#include "monster/monster-processor.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "target/projection-path-calculator.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "world/world.h"

/*!
 * @brief モンスターをペットにする
 * @param PlayerType プレイヤーへの参照ポインタ
 * @param m_ptr モンスター情報構造体の参照ポインタ
 */
void set_pet(PlayerType *player_ptr, MonsterEntity &monster)
{
    QuestCompletionChecker(player_ptr, monster).complete();
    monster.mflag2.set(MonsterConstantFlagType::PET);
    if (monster.get_monrace().kind_flags.has_none_of(alignment_mask)) {
        monster.sub_align = SUB_ALIGN_NEUTRAL;
    }
}

/*!
 * @brief モンスターを怒らせる
 * Anger the monster
 * @param m_ptr モンスター情報構造体の参照ポインタ
 */
void anger_monster(PlayerType *player_ptr, MonsterEntity &monster)
{
    if (AngbandSystem::get_instance().is_phase_out() || !monster.is_friendly()) {
        return;
    }

    const auto m_name = monster_desc(player_ptr, monster, 0);
    msg_print(_("{}は怒った！", "{} gets angry!"), str_upcase_first(m_name));
    monster.set_hostile();
    chg_virtue(player_ptr, Virtue::INDIVIDUALISM, 1);
    chg_virtue(player_ptr, Virtue::HONOUR, -1);
    chg_virtue(player_ptr, Virtue::JUSTICE, -1);
    chg_virtue(player_ptr, Virtue::COMPASSION, -1);
}

/*!
 * @brief モンスターの時間停止処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param m_idx 時間停止を行う敵のモンスターID
 * @param num 時間停止を行った敵が行動できる回数
 * @param vs_player TRUEならば時間停止開始処理を行う
 * @return 時間停止が行われている状態ならばTRUEを返す
 * @details monster_desc() は視認外のモンスターについて「何か」と返してくるので、この関数ではLOSや透明視等を判定する必要はない
 */
bool set_monster_timewalk(PlayerType *player_ptr, MONSTER_IDX m_idx, int num, bool vs_player)
{
    auto &floor = *player_ptr->current_floor_ptr;
    auto &monster = floor.m_list[m_idx];
    auto &world = AngbandWorld::get_instance();
    const auto &monrace = monster.get_real_monrace();
    if (world.timewalk_m_idx) {
        return false;
    }

    if (vs_player) {
        const auto m_name = monster_desc(player_ptr, monster, 0);
        const auto time_message = monrace.get_message(m_name, MonsterMessageType::MESSAGE_TIMESTOP);
        if (time_message) {
            msg_print(*time_message);
        }
        msg_erase();
    }

    world.timewalk_m_idx = m_idx;
    if (vs_player) {
        do_cmd_redraw(player_ptr);
    }

    while (num--) {
        if (!monster.is_valid()) {
            break;
        }

        process_monster(player_ptr, world.timewalk_m_idx);
        monster.reset_target();
        handle_stuff_with_inventory_arrangement(player_ptr);
        if (vs_player) {
            term_xtra(TERM_XTRA_DELAY, 500);
        }
    }

    DeferredUpdateRequests::get_instance().request_monster_update_and_map_redrawing();
    world.timewalk_m_idx = 0;
    const auto p_pos = player_ptr->get_position();
    const auto m_pos = monster.get_position();
    auto should_output_message = floor.has_los_at(m_pos);
    should_output_message &= projectable(floor, p_pos, m_pos);
    if (vs_player || should_output_message) {
        const auto m_name = monster_desc(player_ptr, monster, 0);
        const auto time_message = monrace.get_message(m_name, MonsterMessageType::MESSAGE_TIMESTART);
        if (time_message) {
            msg_print(*time_message);
        }
        msg_erase();
    }

    handle_stuff(player_ptr);
    return true;
}
