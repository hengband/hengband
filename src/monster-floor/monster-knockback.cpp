/*!
 * @file monster-knockback.cpp
 * @brief プレイヤーの攻撃でモンスターを吹き飛ばす処理の実装
 */

#include "monster-floor/monster-knockback.h"
#include "locale/language-switcher.h"
#include "monster/monster-describer.h"
#include "monster/monster-util.h"
#include "system/floor/floor-info.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "view/display-messages.h"

/*!
 * @brief モンスターを最大5マス吹き飛ばす
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param monster 吹き飛ばすモンスター
 * @param vec 1マスごとに動かす向き
 * @details 壁やほかのモンスター、プレイヤーの手前で止まる。1マスも動けないときは何も起こらない。
 */
void MonsterKnockback::push(PlayerType *player_ptr, MonsterEntity &monster, const Pos2DVec &vec)
{
    constexpr auto max_distance = 5;
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto p_pos = player_ptr->get_position();
    const auto pos_from = monster.get_position();
    auto pos_to = pos_from;
    for (auto i = 0; i < max_distance; i++) {
        const auto pos_next = pos_to + vec;
        if (!floor.is_empty_at(pos_next) || (pos_next == p_pos)) {
            break;
        }

        pos_to = pos_next;
    }

    if (pos_to == pos_from) {
        return;
    }

    msg_print(_("{}を吹き飛ばした！", "You blow {} away!"), monster_desc(player_ptr, monster, 0));
    monster.set_target(p_pos);
    move_monster_to(player_ptr, monster, pos_to);
}
